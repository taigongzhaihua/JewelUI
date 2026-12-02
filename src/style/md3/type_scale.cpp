// MD3 type scale (design 08 §5.2). Sizes and line boxes are the documented values;
// the family is the platform UI face with the text stack's fallback chain, so a pack
// never bundles a font.

#include "md3_tokens.hpp"

namespace jewel::style::md3::detail {

std::array<TypeStyle, kTypeScaleCount> typeScale() {
    return {
        typeStep(57.0f, 64.0f, FontWeight::Regular), // DisplayLarge
        typeStep(45.0f, 52.0f, FontWeight::Regular), // DisplayMedium
        typeStep(36.0f, 44.0f, FontWeight::Regular), // DisplaySmall
        typeStep(32.0f, 40.0f, FontWeight::Regular), // HeadlineLarge
        typeStep(28.0f, 36.0f, FontWeight::Regular), // HeadlineMedium
        typeStep(24.0f, 32.0f, FontWeight::Regular), // HeadlineSmall
        typeStep(22.0f, 28.0f, FontWeight::Regular), // TitleLarge
        typeStep(16.0f, 24.0f, FontWeight::Medium),  // TitleMedium
        typeStep(14.0f, 20.0f, FontWeight::Medium),  // TitleSmall
        typeStep(16.0f, 24.0f, FontWeight::Regular), // BodyLarge
        typeStep(14.0f, 20.0f, FontWeight::Regular), // BodyMedium
        typeStep(12.0f, 16.0f, FontWeight::Regular), // BodySmall
        typeStep(14.0f, 20.0f, FontWeight::Medium),  // LabelLarge
        typeStep(12.0f, 16.0f, FontWeight::Medium),  // LabelMedium
        typeStep(11.0f, 16.0f, FontWeight::Medium),  // LabelSmall
    };
}

} // namespace jewel::style::md3::detail
