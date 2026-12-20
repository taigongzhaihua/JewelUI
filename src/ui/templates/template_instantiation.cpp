#include "ui/templates/template_instantiation.hpp"

#include <jewel/core/log.hpp>
#include <jewel/ui/templates/template_registry.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {

Widget* Control::findPart(std::string_view name) const {
    if (!templateInstance_) {
        return nullptr;
    }
    for (const TemplatePartEntry& entry : templateInstance_->parts) {
        if (entry.name == name) {
            return entry.widget;
        }
    }
    return nullptr;
}

namespace detail {

namespace {

// 防止模板树中包含同类型控件，否则会无限展开。
constexpr int kMaxTemplateDepth = 32;
thread_local int templateDepth = 0;

struct TemplateDepthGuard {
    TemplateDepthGuard() { ++templateDepth; }
    ~TemplateDepthGuard() { --templateDepth; }
};

} // namespace

bool TemplateAccess::applyTemplate(Control& control) {
    const auto& registry = defaultTemplateRegistry();
    const auto& own = control.templateOverride();
    if (control.templateApplied_ &&
        (own.isValid() || control.checkedRegistryRevision_ == registry.revision())) {
        return false;
    }

    // 全表变化仅提示重新查找，不能据此丢弃未变化的模板树和用户编辑状态。
    const ControlTemplate* selected = own.isValid() ? &own : nullptr;
    std::uint64_t entryRevision = 0;
    if (!selected) {
        const auto* entry = registry.findEntry(control.typeId(), control.templateKey());
        if (!entry && !control.templateKey().empty()) {
            entry = registry.findEntry(control.typeId(), {});
        }
        if (entry) {
            selected = &entry->value;
            entryRevision = entry->revision;
        }
    }
    control.checkedRegistryRevision_ = registry.revision();
    if (control.templateApplied_ && control.resolvedEntryRevision_ == entryRevision) {
        return false;
    }
    control.resolvedEntryRevision_ = entryRevision;
    control.templateApplied_ = true;

    ControlTemplate candidate = selected ? *selected : control.buildDefaultTemplate();
    if (!candidate.isValid()) {
        if (control.hasTemplateInstance()) {
            replaceInstance(control, nullptr);
        }
        return false;
    }
    if (WidgetAccess::ownsChildTree(control)) {
        log(LogLevel::Warning, "template rejected: control manages its own child tree");
        return false;
    }
    if (!control.isAttached() || templateDepth >= kMaxTemplateDepth) {
        log(LogLevel::Warning, "template instantiation skipped: control is not mountable");
        return false;
    }

    // 在旧树和订阅仍然有效时试装；外部模板不能自行删掉控件要求的部件。
    TemplateAccess staged;
    Ref<Widget> root;
    const auto prepare = [&](const ControlTemplate* contract) {
        TemplateDepthGuard guard;
        Reconciler reconciler;
        root = reconciler.mount(candidate.content(), control.dispatcher(), &staged);
        if (!root || !staged.valid_ || !staged.checkParts(candidate) ||
            (contract != nullptr && !staged.checkParts(*contract))) {
            return false;
        }
        // 内容协调会替换宿主的整个子列表，不能让部件表或绑定指向被替换的节点。
        if (Widget* host = resolveHost(staged.parts_); host && !host->children().empty()) {
            for (const auto& part : staged.parts_) {
                for (auto* parent = part.widget->parent(); parent; parent = parent->parent()) {
                    if (parent == host) {
                        log(LogLevel::Warning, "template part inside replaceable content: " + part.name);
                        return false;
                    }
                }
            }
        }
        for (const auto& binding : candidate.bindings()) {
            const auto target = std::ranges::find(staged.parts_, binding->targetPart(),
                                                  &Control::TemplatePartEntry::name);
            if (target == staged.parts_.end()) {
                log(LogLevel::Warning, "template binding targets a missing part: " +
                                           std::string(binding->targetPart()));
                return false;
            }
        }
        return true;
    };
    ControlTemplate defaults = selected ? control.buildDefaultTemplate() : ControlTemplate{};
    if (!prepare(selected ? &defaults : nullptr)) {
        if (control.hasTemplateInstance() || !defaults.isValid()) {
            return false;
        }
        candidate = std::move(defaults);
        staged = TemplateAccess{};
        if (!prepare(nullptr)) {
            return false;
        }
    }

    auto instance = std::make_unique<Control::TemplateInstance>();
    instance->root = root;
    instance->applied = std::move(candidate);
    instance->parts = std::move(staged.parts_);
    instance->bindings.reserve(instance->applied.bindings().size());
    replaceInstance(control, std::move(instance));
    const auto stillInstalled = [&] {
        return control.templateInstance_ && control.templateInstance_->root == root;
    };
    if (!stillInstalled()) {
        return control.hasTemplateInstance();
    }

    const auto applied = control.templateInstance_->applied;
    for (const auto& binding : applied.bindings()) {
        Widget* target = control.findPart(binding->targetPart());
        auto subscription = binding->connect(control, *target);
        if (!stillInstalled()) {
            return control.hasTemplateInstance();
        }
        control.templateInstance_->bindings.push_back(std::move(subscription));
    }

    control.onApplyTemplate();
    return true;
}

void TemplateAccess::replaceInstance(Control& control, std::unique_ptr<Control::TemplateInstance> instance) {
    Widget* source = control.hasTemplateInstance() ? childHost(control) : &control;
    auto previous = std::exchange(control.templateInstance_, std::move(instance));
    if (previous) {
        previous->bindings.clear();
    }
    Widget* target = control.hasTemplateInstance() ? childHost(control) : &control;
    std::vector<Ref<Widget>> next;
    if (control.hasTemplateInstance()) {
        next.push_back(control.templateInstance_->root);
    }
    if (source && target && !source->children().empty()) {
        // 只迁移业务子项；旧骨架随后正常卸载。纯视觉模板没有宿主，不保留旧内容。
        auto content = WidgetAccess::takeTemplateContent(*source);
        if (target == &control) {
            next = std::move(content);
        } else {
            WidgetAccess::setChildrenQuiet(*target, std::move(content));
        }
    }
    if (static_cast<bool>(previous) != control.hasTemplateInstance()) {
        invalidateMeasureAndPaint(control);
    } else {
        control.invalidateMeasure();
    }
    WidgetAccess::setChildrenQuiet(control, std::move(next));
}

Widget* TemplateAccess::contentHost(Control& control) {
    return control.findPart(kContentPart);
}

Widget* TemplateAccess::childHost(const Control& control) {
    return control.templateInstance_ ? resolveHost(control.templateInstance_->parts) : nullptr;
}

Widget* TemplateAccess::resolveHost(const std::vector<Control::TemplatePartEntry>& parts) {
    auto found = std::ranges::find(parts, kItemsPart, &Control::TemplatePartEntry::name);
    if (found == parts.end()) {
        found = std::ranges::find(parts, kContentPart, &Control::TemplatePartEntry::name);
    }
    if (found == parts.end() || WidgetAccess::ownsChildTree(*found->widget)) {
        return nullptr;
    }
    // 宿主也可能有自己的模板，不能把它的骨架当成业务内容。
    auto* nested = dynamic_cast<Control*>(found->widget);
    return nested && nested->hasTemplateInstance() ? childHost(*nested) : found->widget;
}

const ControlTemplate& TemplateAccess::appliedTemplate(const Control& control) {
    static const ControlTemplate empty;
    return control.templateInstance_ ? control.templateInstance_->applied : empty;
}

void TemplateAccess::recordPart(const Element& element, Widget& widget) {
    const std::string_view name = ElementAccess::part(element);
    if (name.empty()) {
        return;
    }
    if (std::ranges::find(parts_, name, &Control::TemplatePartEntry::name) != parts_.end()) {
        log(LogLevel::Warning, "duplicate template part: " + std::string(name));
        valid_ = false;
        return;
    }
    parts_.push_back({std::string(name), &widget});
}

bool TemplateAccess::checkParts(const ControlTemplate& contract) const {
    for (const TemplatePart& declaration : contract.parts()) {
        const auto found =
            std::ranges::find(parts_, declaration.name, &Control::TemplatePartEntry::name);
        if (found == parts_.end()) {
            if (declaration.required) {
                log(LogLevel::Warning, "template part not found: " + declaration.name);
                return false;
            }
            continue;
        }
        if (!declaration.type.isValid() || found->widget->typeId() != declaration.type) {
            log(LogLevel::Warning, "template part has an unexpected type: " + declaration.name);
            return false;
        }
    }
    return true;
}

} // namespace detail

} // namespace jewel
