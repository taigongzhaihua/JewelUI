// 图层合成与模糊的全屏通道（设计 03 §7.2、§7.3）。
//
// 顶点着色器用一个覆盖全屏的三角形代替四边形。三个片元入口分别负责：直通 alpha 的
// 合成、预乘 alpha 的合成、可分离高斯模糊的一遍。

struct EffectsConstants {
    /// 整组不透明度。
    float opacity;
    /// 模糊标准差，单位源纹理像素。
    float sigma;
    /// 相邻采样点的间隔，单位源纹理像素。
    float sampleStep;
    /// 采样点个数的一半，0 表示只取中心点。
    float sampleRadius;
    /// 采样方向：水平为 (1, 0)，垂直为 (0, 1)。
    float2 direction;
    /// 源纹理的像素倒数。
    float2 texelSize;
    /// 源内容是否已经是预乘 alpha。
    float premultiplied;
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

// 可分离高斯模糊的一遍。
//
// 颜色按预乘 alpha 加权：直通 alpha 的透明像素 rgb 为 0，直接加权会把黑色带进边缘，
// 因此先乘 alpha 再累加；源已经是预乘时直接累加。输出统一为预乘 alpha。
[shader("pixel")]
float4 PSBlur(VSOutput input) : SV_Target {
    const int radius = (int)constants.sampleRadius;
    const float sigma = max(constants.sigma, 1e-3);
    float4 sum = float4(0.0, 0.0, 0.0, 0.0);
    float weightSum = 0.0;
    [loop] for (int index = -radius; index <= radius; ++index) {
        const float offset = (float)index * constants.sampleStep;
        const float weight = exp(-0.5 * offset * offset / (sigma * sigma));
        const float2 uv = input.uv + constants.direction * constants.texelSize * offset;
        const float4 texel = source.SampleLevel(linearSampler, uv, 0);
        const float4 premul =
            constants.premultiplied > 0.5 ? texel : float4(texel.rgb * texel.a, texel.a);
        sum += premul * weight;
        weightSum += weight;
    }
    return weightSum > 0.0 ? sum / weightSum : float4(0.0, 0.0, 0.0, 0.0);
}

// 直通 alpha 的合成：颜色原样输出，只把整组不透明度乘进 alpha。
[shader("pixel")]
float4 PSCompose(VSOutput input) : SV_Target {
    const float4 texel = source.SampleLevel(linearSampler, input.uv, 0);
    return float4(texel.rgb, texel.a * constants.opacity);
}

// 预乘 alpha 的合成：模糊遍的输出，整组不透明度缩放全部通道。
[shader("pixel")]
float4 PSComposePremultiplied(VSOutput input) : SV_Target {
    const float4 texel = source.SampleLevel(linearSampler, input.uv, 0);
    return texel * constants.opacity;
}
