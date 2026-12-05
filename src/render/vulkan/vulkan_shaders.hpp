#pragma once

/// @file
/// @brief 编译进后端的 SPIR-V 着色器字节码。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <cstdint>

namespace jewel::render::vulkan {

// Embedded SPIR-V produced from shaders/clear.hlsl by cmake/ShaderCompile.cmake.
extern const std::uint8_t ClearVS[];
extern const std::size_t ClearVSSize;
extern const std::uint8_t ClearPS[];
extern const std::size_t ClearPSSize;

// Embedded SPIR-V produced from shaders/ui.hlsl. The specialization constants
// pick the distance function and the paint, so one source yields every variant.
extern const std::uint8_t UiVS[];
extern const std::size_t UiVSSize;
extern const std::uint8_t UiPS[];
extern const std::size_t UiPSSize;

// Embedded SPIR-V produced from shaders/text.hlsl. GLYPH_FORMAT picks coverage,
// distance or color sampling.
extern const std::uint8_t TextVS[];
extern const std::size_t TextVSSize;
extern const std::uint8_t TextPS[];
extern const std::size_t TextPSSize;

// Embedded SPIR-V produced from shaders/effects.hlsl. The full-screen pass composites
// an off-screen layer back into its parent target.
extern const std::uint8_t EffectsVS[];
extern const std::size_t EffectsVSSize;
extern const std::uint8_t EffectsComposePS[];
extern const std::size_t EffectsComposePSSize;
extern const std::uint8_t EffectsComposePremultipliedPS[];
extern const std::size_t EffectsComposePremultipliedPSSize;
extern const std::uint8_t EffectsBlurPS[];
extern const std::size_t EffectsBlurPSSize;

} // namespace jewel::render::vulkan
