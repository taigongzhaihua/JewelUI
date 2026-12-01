#pragma once

#include <cstddef>
#include <cstdint>

namespace jewel::render::vulkan {

// Embedded SPIR-V produced from shaders/clear.hlsl by cmake/ShaderCompile.cmake.
extern const std::uint8_t ClearVS[];
extern const std::size_t ClearVSSize;
extern const std::uint8_t ClearPS[];
extern const std::size_t ClearPSSize;

} // namespace jewel::render::vulkan
