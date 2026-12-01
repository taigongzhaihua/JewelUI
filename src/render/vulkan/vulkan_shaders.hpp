#pragma once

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

} // namespace jewel::render::vulkan
