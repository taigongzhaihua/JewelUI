// Jewel Everyday 字号梯度（设计 10 §2.2）。字体是平台 UI 字族加文本栈的回退链，
// 设计包不捆绑字体；行高按字号倍数保存。

#include "everyday_tokens.hpp"

namespace jewel::style::everyday::detail {

std::array<TypeStyle, kTypeScaleCount> typeScale() {
    return {
        typeStep(40.0f, 48.0f, FontWeight::SemiBold), // DisplayLarge
        typeStep(36.0f, 44.0f, FontWeight::SemiBold), // DisplayMedium
        typeStep(32.0f, 40.0f, FontWeight::SemiBold), // DisplaySmall
        typeStep(28.0f, 36.0f, FontWeight::SemiBold), // HeadlineLarge
        typeStep(24.0f, 32.0f, FontWeight::SemiBold), // HeadlineMedium
        typeStep(20.0f, 28.0f, FontWeight::SemiBold), // HeadlineSmall
        typeStep(18.0f, 26.0f, FontWeight::SemiBold), // TitleLarge
        typeStep(16.0f, 24.0f, FontWeight::SemiBold), // TitleMedium
        typeStep(14.0f, 20.0f, FontWeight::SemiBold), // TitleSmall
        typeStep(16.0f, 24.0f, FontWeight::Regular),  // BodyLarge
        typeStep(14.0f, 20.0f, FontWeight::Regular),  // BodyMedium
        typeStep(12.0f, 18.0f, FontWeight::Regular),  // BodySmall
        typeStep(14.0f, 20.0f, FontWeight::Medium),   // LabelLarge
        typeStep(12.0f, 18.0f, FontWeight::Medium),   // LabelMedium
        typeStep(11.0f, 14.0f, FontWeight::SemiBold), // LabelSmall
    };
}

} // namespace jewel::style::everyday::detail
