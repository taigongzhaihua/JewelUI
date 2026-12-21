#pragma once

#include <jewel/style/theme.hpp>

#include <catch_amalgamated.hpp>

// 设计包专项测试守卫（设计 10 §9）。
//
// 现有界面测试里的几何、颜色与变体断言按 MD3 令牌书写；它们只应在 MD3 构建中运行。
// 默认包换成 Everyday 后，用本宏在这些测试开头跳过，而不是把 MD3 专项断言误当成
// 新默认包的测试；Everyday 自身的断言放在独立的 `[everyday]` 测试里。
//
// 这里在运行时比较当前设计包名称后提前返回，而不是使用 Catch2 的 `SKIP`：整组用例
// 都被跳过时 Catch2 会返回“未运行测试”的退出码，ctest 会误判该组失败。

#if defined(JEWEL_DESIGN_IS_MD3)
#define JEWEL_SKIP_UNLESS_MD3() ((void)0)
#else
#define JEWEL_SKIP_UNLESS_MD3()                                                    \
    do {                                                                           \
        if (jewel::Theme::light().packName() != "md3") {                           \
            SUCCEED("MD3-specific visual test skipped: active design is not md3"); \
            return;                                                                \
        }                                                                          \
    } while (false)
#endif

#if defined(JEWEL_DESIGN_IS_EVERYDAY)
#define JEWEL_SKIP_UNLESS_EVERYDAY() ((void)0)
#else
#define JEWEL_SKIP_UNLESS_EVERYDAY()                                               \
    do {                                                                           \
        if (jewel::Theme::light().packName() != "everyday") {                      \
            SUCCEED("Everyday-specific visual test skipped: active design is not everyday"); \
            return;                                                                \
        }                                                                          \
    } while (false)
#endif
