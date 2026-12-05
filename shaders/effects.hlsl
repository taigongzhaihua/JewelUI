// 图层合成的全屏通道（设计 03 §7.2）。
//
// 顶点着色器用一个覆盖全屏的三角形代替四边形；片元着色器把离屏图层按整组不透明度
// 盖回父目标。图层纹理与父目标同为 sRGB、同尺寸，因此只需按 UV 采样。

struct EffectsConstants {
    /// 整组不透明度。
    float opacity;
    float padding0;
    float padding1;
    float padding2;
};

[[vk::push_constant]] ConstantBuffer<EffectsConstants> constants;

[[vk::binding(0, 0)]] SamplerState linearSampler;
[[vk::binding(1, 0)]] Texture2D<float4> source;

struct VSOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
VSOutput VSMain(uint vertexId : SV_VertexID) {
    // 全屏三角形：(0,0)、(2,0)、(0,2) 覆盖整个目标，UV 正好是位置的线性重映射。
    const float2 corner = float2((vertexId << 1u) & 2u, vertexId & 2u);
    VSOutput output;
    output.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
    output.uv = corner;
    return output;
}

// 源内容与目标一样是直通 alpha：颜色原样输出，只把整组不透明度乘进 alpha。
[shader("pixel")]
float4 PSCompose(VSOutput input) : SV_Target {
    const float4 texel = source.SampleLevel(linearSampler, input.uv, 0);
    return float4(texel.rgb, texel.a * constants.opacity);
}
