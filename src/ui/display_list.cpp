#include <jewel/ui/paint_context.hpp>

#include <vector>

#include "ui/paint_internal.hpp"

namespace jewel {

bool DisplayList::empty() const noexcept {
    return data_ == nullptr || data_->commands.empty();
}

std::size_t DisplayList::size() const noexcept {
    return data_ != nullptr ? data_->commands.size() : 0;
}

const PaintCommand& DisplayList::operator[](std::size_t index) const {
    static const std::vector<PaintCommand> empty;
    const std::vector<PaintCommand>& commands = data_ != nullptr ? data_->commands : empty;
    return commands.at(index);
}

std::span<const PaintCommand> DisplayList::commands() const noexcept {
    if (data_ == nullptr) {
        return {};
    }
    return data_->commands;
}

Rect DisplayList::damage() const noexcept {
    return data_ != nullptr ? data_->damage : Rect{};
}

DisplayListKey DisplayList::key() const noexcept {
    return data_ != nullptr ? data_->key : DisplayListKey{};
}

std::size_t DisplayList::drawCount() const noexcept {
    return data_ != nullptr ? data_->drawCount : 0;
}

std::size_t DisplayList::maxClipDepth() const noexcept {
    return data_ != nullptr ? data_->maxClipDepth : 0;
}

std::size_t DisplayList::maxLayerDepth() const noexcept {
    return data_ != nullptr ? data_->maxLayerDepth : 0;
}

} // namespace jewel
