// Glyph quads.
//
// One instanced quad per glyph, sampling a layer of an atlas texture array. The
// atlas format is a specialization constant, so a pipeline samples exactly one
// kind of page and batches never mix formats.

[[vk::constant_id(0)]] const uint GLYPH_FORMAT = 0; // 0 coverage, 1 distance, 2 color

// Must match jewel::render::GlyphInstance in src/render/api/instance.hpp.
struct Glyph {
    float4 rect;        // x, y, width, height in glyph space
    float4 uv;          // u0, v0, u1, v1
    float4 transform;   // m11, m12, m21, m22 (column major)
    float4 color;       // straight alpha paint
    float2 translation; // scene offset in DIP
    uint layer;         // atlas array layer
    uint flags;         // GlyphFormat, redundant with the specialization constant
};

StructuredBuffer<Glyph> glyphs : register(t0);
[[vk::binding(1, 0), vk::combinedImageSampler]] Texture2DArray<float4> coverageAtlas : register(t1);
[[vk::binding(1, 0), vk::combinedImageSampler]] SamplerState coverageSampler : register(s1);
[[vk::binding(2, 0), vk::combinedImageSampler]] Texture2DArray<float4> colorAtlas : register(t2);
[[vk::binding(2, 0), vk::combinedImageSampler]] SamplerState colorSampler : register(s2);

struct PushConstants {
    // 2 * dpiScale / pixel extent for both axes.
    float2 dipToNdc;
    // Unused for glyphs; kept so both pipelines share one layout.
    float paddingDip;
    // Device pixels per DIP.
    float dpiScale;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

// Spread of the signed distance encoding, matching kGlyphSdfSpread.
static const float kSdfSpread = 8.0;
// The rasterizer writes 128 for the outline and 127 steps per spread.
static const float kSdfZero = 128.0;
static const float kSdfScale = 127.0;

struct VSOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
    nointerpolation uint layer : TEXCOORD1;
};

[shader("vertex")]
VSOutput VSMain(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    const Glyph glyph = glyphs[instanceId];

    // Triangle strip over the quad: (0,0), (1,0), (0,1), (1,1).
    const float2 corner = float2(vertexId & 1u, (vertexId >> 1u) & 1u);
    const float2 local = glyph.rect.xy + corner * glyph.rect.zw;
    const float2 world = float2(glyph.transform.x * local.x + glyph.transform.z * local.y,
                                glyph.transform.y * local.x + glyph.transform.w * local.y) +
                         glyph.translation;

    VSOutput output;
    // Vulkan clip space has y pointing down, like scene space.
    output.position = float4(world * constants.dipToNdc + float2(-1.0, -1.0), 0.0, 1.0);
    output.uv = lerp(glyph.uv.xy, glyph.uv.zw, corner);
    output.color = glyph.color;
    output.layer = glyph.layer;
    return output;
}

[shader("pixel")]
float4 PSMain(VSOutput input) : SV_Target {
    float coverage;
    float3 tint;
    if (GLYPH_FORMAT == 2) {
        // Color bitmaps are stored straight alpha, so the texel is the final colour.
        const float4 texel = colorAtlas.Sample(colorSampler, float3(input.uv, (float)input.layer));
        tint = texel.rgb;
        coverage = texel.a;
    } else {
        const float sample =
            coverageAtlas.Sample(coverageSampler, float3(input.uv, (float)input.layer)).r;
        if (GLYPH_FORMAT == 1) {
            // FreeType's SDF encoding: (value - 128) is positive *inside* the
            // outline, in units of the spread. Normalize by the screen-space
            // gradient so the anti-aliasing band stays one pixel wide at any scale
            // or rotation.
            const float inside = (sample * 255.0 - kSdfZero) / kSdfScale * kSdfSpread;
            const float gradient = max(length(float2(ddx(inside), ddy(inside))), 1e-6);
            coverage = saturate(0.5 + inside / gradient);
        } else {
            coverage = sample;
        }
        tint = 1.0;
    }

    if (coverage <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    // Straight-alpha output: the blend unit applies `src.a`.
    return float4(tint * input.color.rgb, input.color.a * coverage);
}
