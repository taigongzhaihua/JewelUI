#include "ui/reconciler.hpp"

#include <jewel/core/log.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ui/behaviors/behavior_collection.hpp"
#include "ui/element_internal.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel::detail {

namespace {

void applyEntry(Widget& widget, const PropertyEntry& entry) {
    if (entry.isBinding()) {
        entry.key->applyBinding(widget, entry.binding.get());
    } else if (entry.key->apply(widget, entry.value.get())) {
        widget.notifyPropertyChanged(*entry.key);
    }
}

// 只比较声明，不拿控件当前值作基准，否则重建会覆盖用户输入。
template <bool Record>
std::uint64_t compareProperties(Widget& widget, const PropertyTable& next, const PropertyTable& prior) {
    std::uint64_t replay = Record ? 0 : UINT64_MAX;
    const auto compare = [&]([[maybe_unused]] std::size_t index, const PropertyEntry& entry,
                             const PropertyEntry* applied) {
        if (!entry.isBinding() && applied && !applied->isBinding() && applied->value &&
            entry.key->equals(applied->value.get(), entry.value.get())) {
            return;
        }
        if constexpr (Record) {
            replay |= std::uint64_t{1} << index;
        }
        applyEntry(widget, entry);
    };
    const bool shared = next.defaults && next.defaults == prior.defaults;
    std::size_t start = 0;
    std::span<const PropertyEntry> previous = prior.entries;
    if (shared) {
        // 新旧覆盖的并集包含本轮省略、需要恢复默认值的槽位。
        const auto base = ElementAccess::properties(next.defaults->prototype);
        auto pending = next.overrides | prior.overrides | next.defaults->replay;
        std::size_t newIndex = 0;
        std::size_t oldIndex = 0;
        while (pending) {
            const auto i = std::countr_zero(pending);
            const auto bit = std::uint64_t{1} << i;
            const auto& current = next.overrides & bit ? next.entries[newIndex++] : base[i];
            const auto& applied = prior.overrides & bit ? prior.entries[oldIndex++] : base[i];
            compare(i, current, &applied);
            pending &= pending - 1;
        }
        start = base.size();
        previous = previous.subspan(oldIndex);
        if (newIndex == next.entries.size()) {
            return replay;
        }
    }
    PropertySlots slots;
    const bool indexed = previous.size() <= PropertySlots::capacity;
    if (indexed) {
        for (std::size_t i = 0; i < previous.size(); ++i) {
            slots.slot(previous, previous[i].key) = static_cast<std::uint8_t>(i + 1);
        }
    }
    const auto lookup = [&](const PropertyEntry& entry) -> const PropertyEntry* {
        std::size_t end = indexed ? slots.slot(previous, entry.key) : previous.size();
        if (!indexed) {
            while (end && previous[end - 1].key != entry.key) {
                --end;
            }
        }
        if (end) {
            return &previous[end - 1];
        }
        if (!shared && prior.defaults) {
            const auto base = ElementAccess::properties(prior.defaults->prototype);
            const auto slot = prior.defaults->positions.find(base, entry.key);
            return slot ? &base[slot - 1] : nullptr;
        }
        return nullptr;
    };
    for (std::size_t i = start, count = next.size(); i < count; ++i) {
        const auto& entry = next[i];
        compare(i, entry, lookup(entry));
    }
    return replay;
}

// 同表第一次复用时记录实际写入的位置，后续只按声明顺序重放这些条目。
void applyProperties(Widget& widget, const Element& element) {
    const auto previousOwner = WidgetAccess::declaredProperties(widget);
    const auto* data = ElementAccess::get(element);
    const auto* next = data ? data->properties.get() : nullptr;
    const auto declared = ElementAccess::properties(element);
    const bool sameTable = data && data->properties == previousOwner;
    auto replay = WidgetAccess::propertyReplayMask(widget);
    // 默认表不含绑定与附加项，生命周期处理只需查看显式声明。
    WidgetAccess::prepareDeclaredBindings(widget, declared, sameTable);
    if (!sameTable && previousOwner) {
        WidgetAccess::clearRemovedAttachments(widget, previousOwner->entries, declared);
    }
    if (!next) {
        replay = 0;
    } else if (sameTable && replay != UINT64_MAX) {
        for (auto pending = replay; pending != 0; pending &= pending - 1) {
            applyEntry(widget, (*next)[std::countr_zero(pending)]);
        }
    } else if (sameTable && next->size() <= 64) {
        replay = compareProperties<true>(widget, *next, *next);
    } else if (previousOwner) {
        replay = compareProperties<false>(widget, *next, *previousOwner);
    } else {
        for (std::size_t i = 0, count = next->size(); i < count; ++i) {
            applyEntry(widget, (*next)[i]);
        }
        replay = UINT64_MAX;
    }
    WidgetAccess::setDeclaredProperties(widget, element, replay);
}

} // namespace

namespace {

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

// 需要移动的保留子控件数量：前驱位置最长递增子序列之外的全部元素。保留控件
// 通过重排子向量移动，因此这只是诊断指标，不是 DOM 成本。
std::size_t countMoves(std::span<std::size_t> previousPositions) {
    // 匹配表已消费，前缀可直接保存各长度的最小尾项。顺序未变时无需二分。
    auto end = previousPositions.begin();
    std::size_t retained = 0;
    for (const std::size_t position : previousPositions) {
        if (position == kNone) {
            continue;
        }
        ++retained;
        if (end == previousPositions.begin() || position > *(end - 1)) {
            *end++ = position;
        } else {
            *std::lower_bound(previousPositions.begin(), end, position) = position;
        }
    }
    return retained - static_cast<std::size_t>(end - previousPositions.begin());
}

// 模板变化时应用控件模板，并回答元素子节点应归属何处：项宿主 PART_Items、
// 内容宿主 PART_Content、控件自己的子列表，或模板拥有整棵树时的“无处”（设计 05 §7.3）。
Widget* childHost(Widget& widget) {
    if (auto* control = dynamic_cast<Control*>(&widget)) {
        TemplateAccess::applyTemplate(*control);
        if (TemplateAccess::hasInstance(*control)) {
            return TemplateAccess::childHost(*control);
        }
    }
    return WidgetAccess::ownsChildTree(widget) ? nullptr : &widget;
}

// 挂载和更新保持相同顺序：先恢复声明回调，最后按最终属性映射命令。
bool applyDeclaration(Widget& widget, const Element& element) {
    const bool applied = WidgetAccess::applyPayload(widget, element);
    const bool hadBehaviors = WidgetAccess::hasAttachments(widget) &&
                              widget.hasAttached(BehaviorAccess::declarationsProperty);
    applyProperties(widget, element);
    if (const Command* command = element.command(); command && *command) {
        WidgetAccess::applyCommand(widget, *command);
    }
    if (hadBehaviors || WidgetAccess::hasAttachments(widget)) {
        auto behaviors = widget.getProperty(BehaviorAccess::declarationsProperty);
        if (hadBehaviors || behaviors) {
            BehaviorAccess::reconcile(widget, std::move(behaviors));
        }
    }
    return applied;
}

void patchFromElement(Widget& widget, const Element& element, ReconcileStats& stats) {
    if (!element.key().empty()) {
        widget.key(element.key());
    }
    if (applyDeclaration(widget, element)) {
        ++stats.updated;
    }
}

} // namespace

Reconciler::Reconciler(WidgetFactoryRegistry& registry) : registry_(registry) {}

Ref<Widget> Reconciler::mount(const Element& element, Dispatcher& dispatcher, TemplateAccess* parts) {
    stats_ = ReconcileStats{};
    return mountElement(element, dispatcher, parts);
}

ReconcileStats Reconciler::reconcile(const Element& element, Widget& parent) {
    stats_ = ReconcileStats{};

    if (auto* component = dynamic_cast<Component*>(&parent)) {
        // A component's subtree always comes from its own build function, so there is
        // nothing to do until it asks for a rebuild; the element only describes the
        // component itself.
        if (component->rebuildRequested()) {
            rebuildComponent(*component);
        }
        return stats_;
    }
    // `parent` stands for the element itself, so its own properties are patched too
    // (a component rebuild hands back a fresh element for the same widget).
    if (element.isValid() && element.type() == parent.typeId()) {
        patchFromElement(parent, element, stats_);
    }
    if (Widget* host = childHost(parent); host != nullptr) {
        auto* content = dynamic_cast<ContentControl*>(&parent);
        if (element.isValid() && content != nullptr && element.children().empty() &&
            content->contentView() == nullptr) {
            const Element value = content->content();
            const Element single[1] = {value};
            reconcileChildren(*host, std::span<const Element>(single, value.isValid() ? 1 : 0));
        } else {
            reconcileChildren(*host, element.children());
        }
    }
    return stats_;
}

ReconcileStats Reconciler::mountHosted(Widget& view) {
    stats_ = ReconcileStats{};
    if (auto* component = dynamic_cast<Component*>(&view); component != nullptr) {
        if (component->rebuildRequested()) {
            rebuildComponent(*component);
        }
    }
    return stats_;
}

ReconcileStats Reconciler::pumpRebuilds(Widget& root) {
    stats_ = ReconcileStats{};
    pumpPendingRebuilds(root);
    return stats_;
}

void Reconciler::pumpPendingRebuilds(Widget& widget) {
    if (auto* component = dynamic_cast<Component*>(&widget);
        component != nullptr && component->rebuildRequested()) {
        rebuildComponent(*component);
    }
    for (const Ref<Widget>& child : widget.children()) {
        if (child != nullptr) {
            pumpPendingRebuilds(*child);
        }
    }
}

ReconcileStats Reconciler::reconcileChild(const Element& element, Widget& parent, std::size_t retainedTail) {
    stats_ = ReconcileStats{};
    const Element single[1] = {element};
    reconcileChildren(parent, std::span<const Element>(single, element.isValid() ? 1 : 0),
                      nullptr, retainedTail);
    return stats_;
}

void Reconciler::rebuildComponent(Component& component) {
    component.clearRebuildRequest();
    const Element built = ComponentAccess::build(component);
    const Element single[1] = {built};
    reconcileChildren(component, std::span<const Element>(single, 1));
}

Ref<Widget> Reconciler::mountElement(const Element& element, Dispatcher& dispatcher, TemplateAccess* parts) {
    // 元素自带工厂（控件自己声明怎么再建一个）：这样没被代码命名的控件类型不会被链接进来，
    // 链接器才裁得掉它们。注册表只处理没有自带工厂的类型。
    Ref<Widget> widget;
    const detail::ElementData::Factory factory = detail::ElementAccess::factory(element);
    if (factory.create != nullptr) {
        widget = factory.create(dispatcher);
    } else {
        widget = registry_.create(element.type(), dispatcher);
    }
    if (!widget) {
        log(LogLevel::Warning,
            "no widget factory for this element type; the control does not provide "
            "JEWEL_INSTANCE_FACTORY and is not registered");
        return {};
    }
    ++stats_.mounted;
    if (parts != nullptr) {
        parts->recordPart(element, *widget);
    }
    // Routing fields live on the element, not in the payload: apply them first so a
    // matched pass can see the key.
    widget->key(element.key());

    applyDeclaration(*widget, element);

    if (auto* component = dynamic_cast<Component*>(widget.get())) {
        rebuildComponent(*component);
    } else if (Widget* host = childHost(*widget); host != nullptr) {
        auto* content = dynamic_cast<ContentControl*>(widget.get());
        if (content != nullptr && element.children().empty() && content->contentView() == nullptr) {
            const Element value = content->content();
            const Element single[1] = {value};
            reconcileChildren(*host, std::span<const Element>(single, value.isValid() ? 1 : 0),
                              parts);
        } else {
            reconcileChildren(*host, element.children(), parts);
        }
    }

    return widget;
}

void Reconciler::updateWidget(Widget& widget, const Element& element, TemplateAccess* parts) {
    if (parts != nullptr) {
        parts->recordPart(element, widget);
    }
    patchFromElement(widget, element, stats_);

    if (auto* component = dynamic_cast<Component*>(&widget)) {
        if (component->rebuildRequested()) {
            rebuildComponent(*component);
        }
        return;
    }
    if (Widget* host = childHost(widget); host != nullptr) {
        auto* content = dynamic_cast<ContentControl*>(&widget);
        if (content != nullptr && element.children().empty() && content->contentView() == nullptr) {
            const Element value = content->content();
            const Element single[1] = {value};
            reconcileChildren(*host, std::span<const Element>(single, value.isValid() ? 1 : 0),
                              parts);
        } else {
            reconcileChildren(*host, element.children(), parts);
        }
    }
}

void Reconciler::reconcileChildren(Widget& parent, std::span<const Element> elements,
                                   TemplateAccess* parts, std::size_t retainedTail) {
    const auto all = parent.children();
    const auto currentSpan = all.first(all.size() - retainedTail);
    if (currentSpan.empty() && elements.empty()) {
        return;
    }
    if (currentSpan.size() == 1 && elements.size() == 1 &&
        currentSpan.front()->key() == elements.front().key() &&
        currentSpan.front()->typeId() == elements.front().type()) {
        const auto child = currentSpan.front();
        updateWidget(*child, elements.front(), parts);
        ++stats_.reused;
        return;
    }
    // 更新可能触发用户回调，保留旧子项的强引用，不跨回调借用父节点的向量。
    std::vector<Ref<Widget>> current(currentSpan.begin(), currentSpan.end());
    std::vector<std::size_t> matched;
    if (!current.empty()) {
        matched.assign(elements.size(), kNone);
    }
    const auto keyed = std::find_if(current.begin(), current.end(),
                                    [](const auto& child) { return !child->key().empty(); });
    if (keyed != current.end()) {
        std::unordered_map<std::string_view, std::size_t> byKey;
        byKey.reserve(static_cast<std::size_t>(current.end() - keyed));
        for (auto it = keyed; it != current.end(); ++it) {
            const auto key = (*it)->key();
            if (!key.empty() && !byKey.emplace(key, it - current.begin()).second) {
                log(LogLevel::Warning, "duplicate child key \"" + std::string(key) +
                                           "\"; the later widget is ignored for matching");
            }
        }
        for (std::size_t index = 0; index < elements.size(); ++index) {
            const auto key = elements[index].key();
            if (key.empty()) {
                continue;
            }
            const auto found = byKey.find(key);
            if (found != byKey.end() && found->second != kNone &&
                current[found->second]->typeId() == elements[index].type()) {
                matched[index] = std::exchange(found->second, kNone);
            }
        }
    }

    // 无键子项只在无键旧项中向前匹配，不能继承已删除键的局部状态。
    std::size_t cursor = 0;
    bool sameOrder = current.size() == elements.size();
    for (std::size_t index = 0; index < matched.size(); ++index) {
        if (elements[index].key().empty()) {
            while (cursor < current.size() &&
                   (!current[cursor]->key().empty() ||
                    current[cursor]->typeId() != elements[index].type())) {
                ++cursor;
            }
            if (cursor < current.size()) {
                matched[index] = cursor++;
            }
        }
        sameOrder = sameOrder && matched[index] == index;
    }
    if (sameOrder) {
        for (std::size_t index = 0; index < current.size(); ++index) {
            updateWidget(*current[index], elements[index], parts);
            ++stats_.reused;
        }
        return;
    }

    std::vector<Ref<Widget>> next;
    next.reserve(elements.size() + retainedTail);
    const auto tail = all.last(retainedTail);
    const std::vector<Ref<Widget>> retained(tail.begin(), tail.end());
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (!matched.empty() && matched[index] != kNone) {
            Ref<Widget> widget = std::move(current[matched[index]]);
            updateWidget(*widget, elements[index], parts);
            ++stats_.reused;
            next.push_back(std::move(widget));
        } else {
            Ref<Widget> widget = mountElement(elements[index], parent.dispatcher(), parts);
            if (widget) {
                next.push_back(std::move(widget));
            }
        }
    }

    for (const auto& child : current) {
        if (child) {
            ++stats_.unmounted;
        }
    }

    stats_.moved += countMoves(matched);
    next.insert(next.end(), retained.begin(), retained.end());
    if (!std::ranges::equal(next, parent.children())) {
        WidgetAccess::setChildren(parent, std::move(next));
    }
}

} // namespace jewel::detail
