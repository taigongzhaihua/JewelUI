// 字形四边形。
//
// 每个字形一个实例化四边形，采样图集纹理数组的一层。图集格式是特化常量，
// 因此一条管线只采样一种页面，批次之间也不会混用格式。

[[vk::constant_id(0)]] const uint GLYPH_FORMAT = 0; // 0 覆盖度，1 距离场，2 彩色

// 必须与 `src/render/api/instance.hpp` 中的 `jewel::render::GlyphInstance` 保持一致。
struct Glyph {
    float4 rect;        // 字形空间中的 x、y、宽、高
    float4 uv;          // u0、v0、u1、v1
    float4 transform;   // m11、m12、m21、m22（列主序）
    float4 color;       // 直通 alpha 的绘制色
    float2 translation; // 场景偏移，单位 DIP
    uint layer;         // 图集数组层
    uint flags;         // `GlyphFormat`，与特化常量重复
};

StructuredBuffer<Glyph> glyphs : register(t0);
[[vk::binding(1, 0), vk::combinedImageSampler]] Texture2DArray<float4> coverageAtlas : register(t1);
[[vk::binding(1, 0), vk::combinedImageSampler]] SamplerState coverageSampler : register(s1);
[[vk::binding(2, 0), vk::combinedImageSampler]] Texture2DArray<float4> colorAtlas : register(t2);
[[vk::binding(2, 0), vk::combinedImageSampler]] SamplerState colorSampler : register(s2);

struct PushConstants {
    // 两个轴上的 2 * dpiScale / 像素尺寸。
    float2 dipToNdc;
    // 字形用不到；保留它以便两条管线共用同一套布局。
    float paddingDip;
    // 每个 DIP 对应的设备像素数。
    float dpiScale;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

// 有符号距离编码的扩散范围，与 `kGlyphSdfSpread` 一致。
static const float kSdfSpread = 8.0;
// 光栅化器把轮廓写成 128，每个扩散范围分 127 步。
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

    // 覆盖四边形的三角形带：(0,0)、(1,0)、(0,1)、(1,1)。
    const float2 corner = float2(vertexId & 1u, (vertexId >> 1u) & 1u);
    const float2 local = glyph.rect.xy + corner * glyph.rect.zw;
    const float2 world = float2(glyph.transform.x * local.x + glyph.transform.z * local.y,
                                glyph.transform.y * local.x + glyph.transform.w * local.y) +
                         glyph.translation;

    VSOutput output;
    // Vulkan 裁剪空间的 y 轴向下，与场景空间一致。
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
        // 彩色位图按直通 alpha 存储，因此纹素就是最终颜色。
        const float4 texel = colorAtlas.Sample(colorSampler, float3(input.uv, (float)input.layer));
        tint = texel.rgb;
        coverage = texel.a;
    } else {
        const float sample =
            coverageAtlas.Sample(coverageSampler, float3(input.uv, (float)input.layer)).r;
        if (GLYPH_FORMAT == 1) {
            // FreeType 的 SDF 编码：`value - 128` 在轮廓“内部”为正，单位是扩散
            // 范围。按屏幕空间梯度归一化，使抗锯齿带在任意缩放或旋转下都保持
            // 一个像素宽。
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
    // 直通 alpha 输出：混合单元会应用 `src.a`。
    return float4(tint * input.color.rgb, input.color.a * coverage);
}
