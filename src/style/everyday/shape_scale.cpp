// Jewel Everyday 形状梯度（设计 10 §2.1）：0/4/6/8/10/12，`Full` 为较短边的一半。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

ShapeTokens shape() {
    return ShapeTokens{0.0f, 4.0f, 6.0f, 8.0f, 10.0f, 12.0f, 0.5f};
}

} // namespace jewel::style::everyday::detail
