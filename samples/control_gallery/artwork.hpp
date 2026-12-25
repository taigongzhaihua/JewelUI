#pragma once

#include <jewel/graphics/svg_document.hpp>

namespace gallery {

inline jewel::SvgDocument appIcon() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M12 2.6 20 7.2v9.6L12 21.4 4 16.8V7.2Z" fill="currentColor"/><path d="M12 6.2 16.4 8.8v5.2L12 16.6 7.6 14V8.8Z" fill="#EDFFFC"/><path d="M12 6.2v10.4M7.6 8.8 16.4 14M16.4 8.8 7.6 14" stroke="#7DE8DD" stroke-width="1.2" fill="none" stroke-linejoin="round"/>
</svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

inline jewel::SvgDocument heroIllustrationDark() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 360 168">
<defs>
  <linearGradient id="sky" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#12313D"/>
    <stop offset="0.5" stop-color="#1B2B52"/>
    <stop offset="1" stop-color="#33245A"/>
  </linearGradient>
  <linearGradient id="gem" x1="0" y1="0" x2="0.8" y2="1">
    <stop offset="0" stop-color="#2ED9C5"/>
    <stop offset="0.55" stop-color="#607FF5"/>
    <stop offset="1" stop-color="#A274F5"/>
  </linearGradient>
  <linearGradient id="glass" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#315E69" stop-opacity="0.9"/>
    <stop offset="1" stop-color="#293C62" stop-opacity="0.88"/>
  </linearGradient>
  <linearGradient id="wave" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#7DE8DD" stop-opacity="0.16"/>
    <stop offset="1" stop-color="#A88BFF" stop-opacity="0.08"/>
  </linearGradient>
  <radialGradient id="halo" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#72E5DA" stop-opacity="0.32"/>
    <stop offset="1" stop-color="#72E5DA" stop-opacity="0"/>
  </radialGradient>
  <radialGradient id="orb" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#9BF4E9" stop-opacity="0.34"/>
    <stop offset="0.7" stop-color="#5FA9C8" stop-opacity="0.14"/>
    <stop offset="1" stop-color="#4B79C8" stop-opacity="0.04"/>
  </radialGradient>
  <radialGradient id="gemGlow" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#6FE0D4" stop-opacity="0.42"/>
    <stop offset="1" stop-color="#6FE0D4" stop-opacity="0"/>
  </radialGradient>
</defs>
<rect x="0" y="0" width="360" height="168" rx="22" fill="url(#sky)"/>
<circle cx="268" cy="58" r="58" fill="url(#halo)"/>
<circle cx="70" cy="116" r="48" fill="#68D9CE" opacity="0.07"/>
<circle cx="300" cy="132" r="28" fill="#A88BFF" opacity="0.13"/>
<path d="M0 128C48 110 96 142 156 128C220 113 274 104 360 124V146C360 158.15 350.15 168 338 168H22C9.85 168 0 158.15 0 146Z" fill="url(#wave)"/>
<path d="M0 142C60 126 118 150 180 138C246 125 300 118 360 136V146C360 158.15 350.15 168 338 168H22C9.85 168 0 158.15 0 146Z" fill="#8FD8E8" opacity="0.07"/>
<circle cx="72" cy="132" r="26" fill="url(#orb)"/>
<circle cx="64" cy="124" r="6" fill="#FFFFFF" opacity="0.32"/>
<rect x="30" y="32" width="122" height="78" rx="16" fill="url(#glass)" stroke="#78A7B5" stroke-opacity="0.55"/>
<rect x="44" y="46" width="36" height="36" rx="11" fill="#1FB3A6"/>
<path d="M54 64l6 6 12-14" stroke="#FFFFFF" stroke-width="3" fill="none" stroke-linecap="round" stroke-linejoin="round"/>
<rect x="92" y="48" width="44" height="8" rx="4" fill="#D4F1F1" opacity="0.82"/>
<rect x="92" y="62" width="32" height="6" rx="3" fill="#D4F1F1" opacity="0.38"/>
<rect x="44" y="92" width="92" height="7" rx="3.5" fill="#7F93F0" opacity="0.22"/>
<rect x="44" y="92" width="58" height="7" rx="3.5" fill="url(#gem)" opacity="0.78"/>
<path d="M40 42C56 36 78 35 96 37" stroke="#FFFFFF" stroke-opacity="0.32" stroke-width="2" fill="none" stroke-linecap="round"/>
<rect x="206" y="22" width="122" height="64" rx="16" fill="url(#glass)" stroke="#78A7B5" stroke-opacity="0.5"/>
<rect x="220" y="36" width="18" height="18" rx="6" fill="#9B7BF0"/>
<rect x="246" y="38" width="62" height="8" rx="4" fill="#D4F1F1" opacity="0.76"/>
<rect x="246" y="53" width="42" height="6" rx="3" fill="#D4F1F1" opacity="0.34"/>
<rect x="220" y="66" width="92" height="6" rx="3" fill="#7F93F0" opacity="0.34"/>
<path d="M214 32C232 27 256 26 276 28" stroke="#FFFFFF" stroke-opacity="0.28" stroke-width="2" fill="none" stroke-linecap="round"/>
<circle cx="218" cy="70" r="44" fill="url(#gemGlow)"/>
<path d="M178 58L218 38L258 58L218 78Z" fill="url(#gem)" opacity="0.97"/>
<path d="M178 58L218 78V108L178 88Z" fill="#1FB3A7" opacity="0.92"/>
<path d="M258 58L218 78V108L258 88Z" fill="#6E5AD2" opacity="0.92"/>
<path d="M218 78V108" stroke="#FFFFFF" stroke-width="2" opacity="0.55"/>
<path d="M218 38L258 58L218 78L178 58Z" fill="none" stroke="#FFFFFF" stroke-width="2" opacity="0.65"/>
<path d="M198 52L218 42L218 56Z" fill="#FFFFFF" opacity="0.22"/>
<rect x="156" y="124" width="46" height="20" rx="10" fill="url(#glass)" stroke="#78A7B5" stroke-opacity="0.5"/>
<circle cx="167" cy="134" r="3" fill="#55D8CA"/>
<rect x="175" y="131" width="18" height="5" rx="2.5" fill="#D4F1F1" opacity="0.5"/>
<circle cx="302" cy="114" r="13" fill="#E8FFFB" opacity="0.92"/>
<path d="M302 106v16M294 114h16" stroke="#0F6D69" stroke-width="2.4" stroke-linecap="round"/>
<circle cx="122" cy="126" r="7" fill="#7DE8DD" opacity="0.72"/>
<path d="M148 22l2.2 5.2L155 29l-4.8 1.8L148 36l-2.2-5.2L141 29l4.8-1.8Z" fill="#FFFFFF" opacity="0.88"/>
<path d="M318 24l1.9 4.6 4.7 1.9-4.7 1.9-1.9 4.6-1.9-4.6-4.7-1.9 4.7-1.9Z" fill="#FFFFFF" opacity="0.78"/>
<path d="M170 136l1.4 3.3 3.3 1.2-3.3 1.2-1.4 3.3-1.4-3.3-3.3-1.2 3.3-1.2Z" fill="#FFFFFF" opacity="0.55"/>
<circle cx="290" cy="92" r="3" fill="#FFFFFF" opacity="0.68"/>
</svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

inline jewel::SvgDocument heroIllustration() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 360 168">
<defs>
  <linearGradient id="sky" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#CFF6EC"/>
    <stop offset="0.5" stop-color="#D8E4FF"/>
    <stop offset="1" stop-color="#F0E0FF"/>
  </linearGradient>
  <linearGradient id="gem" x1="0" y1="0" x2="0.8" y2="1">
    <stop offset="0" stop-color="#16B8A6"/>
    <stop offset="0.55" stop-color="#4E63D6"/>
    <stop offset="1" stop-color="#8B57DC"/>
  </linearGradient>
  <linearGradient id="glass" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#FFFFFF" stop-opacity="0.88"/>
    <stop offset="1" stop-color="#EFFAFF" stop-opacity="0.62"/>
  </linearGradient>
  <linearGradient id="wave" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#FFFFFF" stop-opacity="0.4"/>
    <stop offset="1" stop-color="#D8E8FF" stop-opacity="0.18"/>
  </linearGradient>
  <radialGradient id="halo" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#FFFFFF" stop-opacity="0.8"/>
    <stop offset="1" stop-color="#FFFFFF" stop-opacity="0"/>
  </radialGradient>
  <radialGradient id="orb" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#FFFFFF" stop-opacity="0.78"/>
    <stop offset="0.7" stop-color="#C4F1EA" stop-opacity="0.36"/>
    <stop offset="1" stop-color="#BDEBFF" stop-opacity="0.14"/>
  </radialGradient>
  <radialGradient id="gemGlow" cx="0.5" cy="0.5" r="0.5">
    <stop offset="0" stop-color="#7CE7DC" stop-opacity="0.4"/>
    <stop offset="1" stop-color="#7CE7DC" stop-opacity="0"/>
  </radialGradient>
</defs>
<rect x="0" y="0" width="360" height="168" rx="22" fill="url(#sky)"/>
<circle cx="268" cy="58" r="58" fill="url(#halo)"/>
<circle cx="70" cy="116" r="48" fill="#FFFFFF" opacity="0.22"/>
<circle cx="300" cy="132" r="28" fill="#B79AFF" opacity="0.18"/>
<path d="M0 128C48 110 96 142 156 128C220 113 274 104 360 124V146C360 158.15 350.15 168 338 168H22C9.85 168 0 158.15 0 146Z" fill="url(#wave)"/>
<path d="M0 142C60 126 118 150 180 138C246 125 300 118 360 136V146C360 158.15 350.15 168 338 168H22C9.85 168 0 158.15 0 146Z" fill="#FFFFFF" opacity="0.24"/>
<circle cx="72" cy="132" r="26" fill="url(#orb)"/>
<circle cx="64" cy="124" r="7" fill="#FFFFFF" opacity="0.6"/>
<rect x="30" y="32" width="122" height="78" rx="16" fill="url(#glass)" stroke="#FFFFFF" stroke-opacity="0.78"/>
<rect x="44" y="46" width="36" height="36" rx="11" fill="url(#gem)" opacity="0.9"/>
<path d="M54 64l6 6 12-14" stroke="#FFFFFF" stroke-width="3" fill="none" stroke-linecap="round" stroke-linejoin="round"/>
<rect x="92" y="48" width="44" height="8" rx="4" fill="#25434B" opacity="0.72"/>
<rect x="92" y="62" width="32" height="6" rx="3" fill="#25434B" opacity="0.32"/>
<rect x="44" y="92" width="92" height="7" rx="3.5" fill="#4E63D6" opacity="0.18"/>
<rect x="44" y="92" width="58" height="7" rx="3.5" fill="url(#gem)" opacity="0.72"/>
<path d="M40 42C56 36 78 35 96 37" stroke="#FFFFFF" stroke-opacity="0.65" stroke-width="2" fill="none" stroke-linecap="round"/>
<rect x="206" y="22" width="122" height="64" rx="16" fill="url(#glass)" stroke="#FFFFFF" stroke-opacity="0.7"/>
<rect x="220" y="36" width="18" height="18" rx="6" fill="#8260D8" opacity="0.9"/>
<rect x="246" y="38" width="62" height="8" rx="4" fill="#25434B" opacity="0.68"/>
<rect x="246" y="53" width="42" height="6" rx="3" fill="#25434B" opacity="0.3"/>
<rect x="220" y="66" width="92" height="6" rx="3" fill="#4E63D6" opacity="0.28"/>
<path d="M214 32C232 27 256 26 276 28" stroke="#FFFFFF" stroke-opacity="0.62" stroke-width="2" fill="none" stroke-linecap="round"/>
<circle cx="218" cy="70" r="44" fill="url(#gemGlow)"/>
<path d="M178 58L218 38L258 58L218 78Z" fill="url(#gem)" opacity="0.95"/>
<path d="M178 58L218 78V108L178 88Z" fill="#169C95" opacity="0.88"/>
<path d="M258 58L218 78V108L258 88Z" fill="#5A4AB8" opacity="0.88"/>
<path d="M218 78V108" stroke="#FFFFFF" stroke-width="2" opacity="0.5"/>
<path d="M218 38L258 58L218 78L178 58Z" fill="none" stroke="#FFFFFF" stroke-width="2" opacity="0.6"/>
<path d="M198 52L218 42L218 56Z" fill="#FFFFFF" opacity="0.3"/>
<rect x="156" y="124" width="46" height="20" rx="10" fill="url(#glass)" stroke="#FFFFFF" stroke-opacity="0.7"/>
<circle cx="167" cy="134" r="3" fill="#16B8A6"/>
<rect x="175" y="131" width="18" height="5" rx="2.5" fill="#25434B" opacity="0.45"/>
<circle cx="302" cy="114" r="13" fill="#FFFFFF" opacity="0.9"/>
<path d="M302 106v16M294 114h16" stroke="#0F6D69" stroke-width="2.4" stroke-linecap="round"/>
<circle cx="122" cy="126" r="7" fill="#FFFFFF" opacity="0.72"/>
<path d="M148 22l2.2 5.2L155 29l-4.8 1.8L148 36l-2.2-5.2L141 29l4.8-1.8Z" fill="#FFFFFF" opacity="0.9"/>
<path d="M318 24l1.9 4.6 4.7 1.9-4.7 1.9-1.9 4.6-1.9-4.6-4.7-1.9 4.7-1.9Z" fill="#FFFFFF" opacity="0.84"/>
<path d="M170 136l1.4 3.3 3.3 1.2-3.3 1.2-1.4 3.3-1.4-3.3-3.3-1.2 3.3-1.2Z" fill="#FFFFFF" opacity="0.6"/>
<circle cx="290" cy="92" r="3" fill="#FFFFFF" opacity="0.7"/>
</svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

} // namespace gallery