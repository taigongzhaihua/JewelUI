#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/panel.hpp>

namespace jewel {

/// Flowing rows that wrap at the available width (design 05 §5.2).
///
/// Children are placed left to right until the next one would overflow the content
/// box, then a new line starts. Children are never stretched: each keeps its own
/// measured size, so `spacing` and `lineSpacing` are the only knobs.
class JEWEL_API Wrap : public Panel {
public:
    explicit Wrap(Dispatcher& dispatcher);

    TypeId typeId() const noexcept override { return typeIdOf<Wrap>(); }

    /// Gap between neighbours on one line, in DIP.
    Wrap& spacing(float value);
    /// Gap between lines, in DIP.
    Wrap& lineSpacing(float value);

    float spacing() const noexcept { return spacing_; }

    float lineSpacing() const noexcept { return lineSpacing_; }

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;

private:
    float spacing_ = 0.0f;
    float lineSpacing_ = 0.0f;
};

} // namespace jewel
