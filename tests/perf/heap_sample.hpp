#pragma once

#if defined(_MSC_VER)
#include <catch_amalgamated.hpp>
#include <cstddef>
#include <malloc.h>
#include <utility>

namespace {

/// @brief 统计 CRT 活跃堆块数和字节数，可同时统计指定大小的块数。
/// @param[in] blockSize 目标块大小。
/// @param[out] matchingBlocks 匹配块数，可为空。
/// @return 活跃块数与字节数。
inline auto heap(std::size_t blockSize = 0, std::size_t* matchingBlocks = nullptr) {
    _HEAPINFO entry{};
    std::size_t blocks = 0;
    std::size_t bytes = 0;
    std::size_t matches = 0;
    int status;
    while ((status = _heapwalk(&entry)) == _HEAPOK) {
        if (entry._useflag == _USEDENTRY) {
            ++blocks;
            bytes += entry._size;
            matches += entry._size == blockSize;
        }
    }
    REQUIRE(status == _HEAPEND);
    if (matchingBlocks) {
        *matchingBlocks = matches;
    }
    return std::pair{blocks, bytes};
}

} // namespace
#endif
