#include "ui/reconciler.hpp"

#include <jewel/core/log.hpp>
#include <jewel/ui/component.hpp>

#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ui/element_internal.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel::detail {

namespace {

// 把元素携带的附加布局属性写入为它创建或匹配的控件。控件会忽略未变化的值，
// 因此重复声明相同内容不会造成失效；上一次由元素声明、这次删掉的项会被清除。
void applyAttachments(Widget& widget, const Element& element) {
    const auto attachments = ElementAccess::attachments(element);
    std::vector<TypeId> declared;
    declared.reserve(attachments.size());
    for (const auto& entry : attachments) {
        declared.push_back(entry.first);
    }
    const std::vector<TypeId>& previous = WidgetAccess::declaredAttachments(widget);
    for (TypeId property : previous) {
        if (std::find(declared.begin(), declared.end(), property) == declared.end()) {
            widget.clearAttached(property);
        }
    }
    for (const auto& entry : attachments) {
        WidgetAccess::applyAttachment(widget, entry.first, entry.second);
    }
    WidgetAccess::setDeclaredAttachments(widget, std::move(declared));
}

// 该键上一次应用的声明取值是否与这次相同；同一键出现两次时以后出现的为准。
bool declaresSameValue(const std::vector<PropertyEntry>& previous, const PropertyEntry& entry) {
    const PropertyEntry* applied = nullptr;
    for (const PropertyEntry& candidate : previous) {
        if (candidate.key == entry.key) {
            applied = &candidate;
        }
    }
    if (applied == nullptr || applied->isBinding() || applied->value == nullptr) {
        return false;
    }
    return entry.key->equals(applied->value.get(), entry.value.get());
}

// 应用元素的属性表（设计 05 §3.4）：值走属性键的写入路径，绑定推送快照并
// 保持订阅。
//
// 只写入"声明本身变了"的取值。控件里由用户交互产生的状态（输入框的文本、开关
// 的位置）不该因为宿主重建而回到声明时的默认值——点一下按钮触发 `setState`，
// 再把元素表原样推一遍就会把这些状态清掉。
void applyProperties(Widget& widget, const Element& element) {
    const std::span<const PropertyEntry> declared = ElementAccess::properties(element);
    const std::vector<PropertyEntry>& previous = WidgetAccess::declaredProperties(widget);
    for (const PropertyEntry& entry : declared) {
        if (entry.key == nullptr) {
            continue;
        }
        if (entry.isBinding()) {
            entry.key->applyBinding(widget, entry.binding.get());
        } else if (entry.value != nullptr && !declaresSameValue(previous, entry)) {
            if (entry.key->apply(widget, entry.value.get())) {
                // A real change on an element-supplied value notifies like any other
                // write, so observers see one stream regardless of who wrote.
                widget.notifyPropertyChanged(*entry.key);
            }
        }
    }
    WidgetAccess::setDeclaredProperties(widget, declared);
}

} // namespace

namespace {

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

// 需要移动的保留子控件数量：前驱位置最长递增子序列之外的全部元素。保留控件
// 通过重排子向量移动，因此这只是诊断指标，不是 DOM 成本。
std::size_t countMoves(std::span<const std::size_t> previousPositions) {
    std::vector<std::size_t> tails;
    std::size_t retained = 0;
    for (const std::size_t position : previousPositions) {
        if (position == kNone) {
            continue;
        }
        ++retained;
        const auto slot = std::lower_bound(tails.begin(), tails.end(), position);
        if (slot == tails.end()) {
            tails.push_back(position);
        } else {
            *slot = position;
        }
    }
    return retained - tails.size();
}

// 模板变化时应用控件模板，并回答元素子节点应归属何处：项宿主 PART_Items、
// 内容宿主 PART_Content、控件自己的子列表，或模板拥有整棵树时的“无处”（设计 05 §7.3）。
Widget* childHost(Widget& widget) {
    auto* control = dynamic_cast<Control*>(&widget);
    if (control == nullptr) {
        return &widget;
    }
    TemplateAccess::applyTemplate(*control);
    if (Widget* host = TemplateAccess::itemsHost(*control); host != nullptr) {
        return host;
    }
    if (Widget* host = TemplateAccess::contentHost(*control); host != nullptr) {
        return host;
    }
    return TemplateAccess::hasInstance(*control) ? nullptr : &widget;
}

bool sameOrder(std::span<const Ref<Widget>> lhs, std::span<const Ref<Widget>> rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (lhs[index].get() != rhs[index].get()) {
            return false;
        }
    }
    return true;
}

// 把元素自身属性复制到代表它的控件：键、载荷（仅当版本变化）与附加布局属性。
void patchFromElement(Widget& widget, const Element& element, ReconcileStats& stats) {
    if (!element.key().empty()) {
        widget.key(element.key());
    }
    const std::uint64_t applied = WidgetAccess::appliedVersion(widget);
    // Version 0 means the element carries no property snapshot, so it is always
    // applied rather than assumed unchanged.
    if (element.version() == 0 || element.version() != applied) {
        if (const std::shared_ptr<const ElementPayload> payload = ElementAccess::payload(element);
            payload != nullptr) {
            WidgetAccess::applyElement(widget, *payload);
            ++stats.updated;
        }
        WidgetAccess::markAppliedVersion(widget, element.version());
    }
    applyProperties(widget, element);
    applyAttachments(widget, element);
    if (const Command* command = ElementAccess::command(element); command != nullptr) {
        WidgetAccess::applyCommand(widget, *command);
    }
}

} // namespace

Reconciler::Reconciler(WidgetFactoryRegistry& registry) : registry_(registry) {}

Ref<Widget> Reconciler::mount(const Element& element, Dispatcher& dispatcher) {
    stats_ = ReconcileStats{};
    return mountElement(element, dispatcher, false);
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
        reconcileChildren(*host, element.children());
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

ReconcileStats Reconciler::reconcileChild(const Element& element, Widget& parent) {
    stats_ = ReconcileStats{};
    if (!element.isValid()) {
        reconcileChildren(parent, std::span<const Element>{});
        return stats_;
    }
    const Element single[1] = {element};
    reconcileChildren(parent, std::span<const Element>(single, 1));
    return stats_;
}

void Reconciler::rebuildComponent(Component& component) {
    component.clearRebuildRequest();
    const Element built = ComponentAccess::build(component);
    const Element single[1] = {built};
    reconcileChildren(component, std::span<const Element>(single, 1));
}

Ref<Widget> Reconciler::mountElement(const Element& element, Dispatcher& dispatcher, bool loaded) {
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
    // Routing fields live on the element, not in the payload: apply them first so a
    // matched pass can see the key.
    widget->key(element.key());

    if (const std::shared_ptr<const ElementPayload> payload = ElementAccess::payload(element);
        payload != nullptr) {
        WidgetAccess::applyElement(*widget, *payload);
    }
    applyProperties(*widget, element);
    applyAttachments(*widget, element);
    if (const Command* command = ElementAccess::command(element); command != nullptr) {
        WidgetAccess::applyCommand(*widget, *command);
    }
    WidgetAccess::markAppliedVersion(*widget, element.version());

    if (loaded) {
        WidgetAccess::setLoaded(*widget, true);
    }

    if (auto* component = dynamic_cast<Component*>(widget.get())) {
        rebuildComponent(*component);
    } else if (Widget* host = childHost(*widget); host != nullptr) {
        reconcileChildren(*host, element.children());
    }

    if (loaded) {
        notifyMounted(*widget);
    }
    return widget;
}

void Reconciler::updateWidget(Widget& widget, const Element& element) {
    patchFromElement(widget, element, stats_);

    if (auto* component = dynamic_cast<Component*>(&widget)) {
        if (component->rebuildRequested()) {
            rebuildComponent(*component);
        }
        return;
    }
    if (Widget* host = childHost(widget); host != nullptr) {
        reconcileChildren(*host, element.children());
    }
}

void Reconciler::reconcileChildren(Widget& parent, std::span<const Element> elements) {
    const std::span<const Ref<Widget>> currentSpan = parent.children();
    const std::vector<Ref<Widget>> current(currentSpan.begin(), currentSpan.end());

    std::vector<std::size_t> matched(elements.size(), kNone);
    std::vector<bool> used(current.size(), false);

    // 1) Keyed children match by key, wherever they moved to.
    std::unordered_map<std::string_view, std::size_t> byKey;
    byKey.reserve(current.size());
    for (std::size_t index = 0; index < current.size(); ++index) {
        const std::string_view key = current[index]->key();
        if (key.empty()) {
            continue;
        }
        if (!byKey.emplace(key, index).second) {
            log(LogLevel::Warning,
                "duplicate child key \"" + std::string(key) +
                    "\"; the later widget is ignored "
                    "for matching");
        }
    }
    for (std::size_t index = 0; index < elements.size(); ++index) {
        const std::string_view key = elements[index].key();
        if (key.empty()) {
            continue;
        }
        const auto found = byKey.find(key);
        if (found == byKey.end() || used[found->second]) {
            continue;
        }
        const std::size_t position = found->second;
        if (current[position]->typeId() != elements[index].type()) {
            // Same key, different type: remount instead of reusing the widget.
            continue;
        }
        matched[index] = position;
        used[position] = true;
    }

    // 2) Unkeyed children match the next unused child of the same type.
    std::size_t cursor = 0;
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (matched[index] != kNone || !elements[index].key().empty()) {
            continue;
        }
        while (cursor < current.size() &&
               (used[cursor] || current[cursor]->typeId() != elements[index].type())) {
            ++cursor;
        }
        if (cursor < current.size()) {
            matched[index] = cursor;
            used[cursor] = true;
            ++cursor;
        }
    }

    // 3) Keep matched widgets, mount the rest, and remember where each came from so
    //    moves can be counted.
    std::vector<Ref<Widget>> next;
    next.reserve(elements.size());
    std::vector<std::size_t> previousPositions;
    previousPositions.reserve(elements.size());
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (matched[index] != kNone) {
            Ref<Widget> widget = current[matched[index]];
            updateWidget(*widget, elements[index]);
            ++stats_.reused;
            previousPositions.push_back(matched[index]);
            next.push_back(std::move(widget));
        } else {
            Ref<Widget> widget =
                mountElement(elements[index], parent.dispatcher(), parent.isLoaded());
            if (widget) {
                previousPositions.push_back(kNone);
                next.push_back(std::move(widget));
            }
        }
    }

    // 4) Everything that was not matched leaves the tree.
    for (std::size_t index = 0; index < current.size(); ++index) {
        if (used[index]) {
            continue;
        }
        notifyUnmounted(*current[index]);
        ++stats_.unmounted;
    }

    stats_.moved += countMoves(previousPositions);

    if (!sameOrder(next, currentSpan)) {
        WidgetAccess::setChildren(parent, std::move(next));
    }
}

void Reconciler::notifyMounted(Widget& widget) {
    // Each widget is notified once, by the call that mounted it; the subtree is not
    // walked again here.
    if (auto* component = dynamic_cast<Component*>(&widget)) {
        ComponentAccess::notifyMounted(*component);
    }
}

void Reconciler::notifyUnmounted(Widget& widget) {
    if (!widget.isLoaded()) {
        return;
    }
    if (auto* component = dynamic_cast<Component*>(&widget)) {
        ComponentAccess::notifyUnmounted(*component);
    }
    for (const Ref<Widget>& child : widget.children()) {
        notifyUnmounted(*child);
    }
    WidgetAccess::setLoaded(widget, false);
}

} // namespace jewel::detail
