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
    /// 裁剪形状的中心，单位目标像素。
    float2 maskCenter;
    /// 裁剪形状的半尺寸，单位目标像素。
    float2 maskHalfSize;
    /// 上排圆角半径（左上、右上），单位目标像素。
    float2 maskRadiiTop;
    /// 下排圆角半径（右下、左下），单位目标像素。
    float2 maskRadiiBottom;
    /// 距离场贴图覆盖范围的左上角，单位目标像素。
    float2 maskCoverOrigin;
    /// 距离场贴图覆盖范围的尺寸，单位目标像素。
    float2 maskCoverSize;
    /// 源内容是否已经是预乘 alpha。
    float premultiplied;
    /// 是否启用裁剪形状遮罩。
    float maskEnabled;
    /// 遮罩种类：0 圆角矩形、1 椭圆、2 路径距离场贴图。
    float maskKind;
    /// 亚克力噪点的不透明度，0 表示不加噪点。
    float noiseOpacity;
    /// 噪点缩放：1 表示一个噪点纹素对应一个设备像素。
    float noiseScale;
    /// @brief 距离场贴图的编码范围，单位 DIP。
    float maskRange;
    /// @brief DIP 到目标像素的比例。
    float maskDipToPixel;
    /// 背景明度修正，-1..1，0 表示不修正。
    float luminosity;
    /// 背景饱和度修正，1 表示不改变，0 表示完全去饱和。
    float saturation;
    float padding0;
    float padding1;
    float padding2;
};

[[vk::push_constant]] ConstantBuffer<EffectsConstants> constants;

[[vk::binding(0, 0)]] SamplerState linearSampler;
[[vk::binding(1, 0)]] Texture2D<float4> source;
[[vk::binding(2, 0)]] Texture2D<float4> maskTexture;

// 裁剪形状的覆盖度：输入是目标像素坐标，边界带 1 像素抗锯齿。
//
// 遮罩按裁剪形状解析求值：圆角矩形（四角半径可以不同）与椭圆。裁剪框本身仍由
// 剪刀矩形快速排除，这里只把模糊扩散到形状之外的那一部分裁掉。
float MaskCoverage(float2 pixel) {
    if (constants.maskEnabled < 0.5) {
        return 1.0;
    }
    const float2 local = pixel - constants.maskCenter;
    const float2 halfSize = max(constants.maskHalfSize, float2(0.5, 0.5));
    if (constants.maskKind > 1.5) {
        // 路径距离场：贴图覆盖 `maskCover`，alpha 通道线性存放编码后的有符号距离。
        // 解码与 `render::encodeDistance()` 对称：平方根编码让紧贴边界的一段精度更高。
        const float2 span = max(constants.maskCoverSize, float2(1e-6, 1e-6));
        const float2 uv = (pixel - constants.maskCoverOrigin) / span;
        const float encoded = maskTexture.SampleLevel(linearSampler, uv, 0).a;
        const float magnitude = (encoded - 0.5) * 2.0;
        const float distanceDip =
            sign(magnitude) * magnitude * magnitude * constants.maskRange;
        return saturate(0.5 - distanceDip * constants.maskDipToPixel);
    }
    if (constants.maskKind > 0.5) {
        // 椭圆：归一化距离换回像素，得到近似的有符号距离。
        const float2 q = local / halfSize;
        const float distanceToEdge = (length(q) - 1.0) * min(halfSize.x, halfSize.y);
        return saturate(0.5 - distanceToEdge);
    }
    const float2 q = abs(local);
    // 目标像素的 y 轴向下：上半平面是负的 local.y。
    const float corner = (local.x > 0.0)
                             ? ((local.y > 0.0) ? constants.maskRadiiBottom.x
                                                : constants.maskRadiiTop.y)
                             : ((local.y > 0.0) ? constants.maskRadiiBottom.y
                                                : constants.maskRadiiTop.x);
    const float radius = clamp(corner, 0.0, min(halfSize.x, halfSize.y));
    const float2 d = q - halfSize + radius;
    const float outside = length(max(d, float2(0.0, 0.0)));
    const float inside = min(max(d.x, d.y), 0.0);
    return saturate(0.5 - (outside + inside - radius));
}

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

// 32 位整数哈希：比 sin 便宜，且没有负数取整带来的条纹。
float Hash12(float2 cell) {
    const uint2 p = uint2(int2(cell));
    uint h = (p.x * 0x27d4eb2du) ^ (p.y * 0x9e3779b9u);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return float(h) * (1.0 / 4294967296.0);
}

// 亚克力噪点：每个设备像素取一个哈希值，返回 -0.5..0.5。
//
// 颗粒必须是一个设备像素——任何跨像素的平滑（帐篷核、双线性插值）都会让相邻像素共享
// 权重，视觉上变成两像素的斑块，看起来又粗又像脏抹布。柔和靠的是**低振幅**：这里只
// 负责给出均匀、无结构的随机值，强度由 `noiseOpacity` 控制。
float Grain(float2 pixel) {
    return Hash12(floor(pixel)) - 0.5;
}

// 把 0..1 的 `noiseOpacity` 映射到最多约 ±17% 灰阶的颗粒。
//
// Windows 亚克力的噪点标准差只有一两个灰阶：看得见纹理，但看不出"点"。
static const float kGrainGain = 0.35;

// 直通 alpha 的合成：颜色原样输出，只把整组不透明度与裁剪遮罩乘进 alpha。
[shader("pixel")]
float4 PSCompose(VSOutput input) : SV_Target {
    const float4 texel = source.SampleLevel(linearSampler, input.uv, 0);
    const float coverage = constants.opacity * MaskCoverage(input.position.xy);
    return float4(texel.rgb, texel.a * coverage);
}

// 预乘 alpha 的合成：模糊遍的输出，整组不透明度与裁剪遮罩缩放全部通道。
//
// 亚克力材质（`AcrylicBrush`）在这一步做背景修正并叠加单像素噪点：明度/饱和度作用在
// 模糊后的背景上（tint 由组内的纯色形状随后叠加），噪点按目标像素采样。
//
// 两步都在 gamma 空间做：渲染目标是 sRGB 格式、着色器写的是线性值，在线性空间直接
// 加减会给暗部带来远超预期的亮度跳变（同一个偏移在暗部换算出的 sRGB 差值是亮部的
// 好几倍），表现为大面积色块而不是细颗粒。
[shader("pixel")]
float4 PSComposePremultiplied(VSOutput input) : SV_Target {
    const float4 texel = source.SampleLevel(linearSampler, input.uv, 0);
    const float coverage = constants.opacity * MaskCoverage(input.position.xy);
    float4 color = texel * coverage;
    if (color.a <= 0.0) {
        return color;
    }
    float3 encoded = pow(saturate(color.rgb / color.a), 1.0 / 2.2);
    if (constants.saturation != 1.0) {
        const float luma = dot(encoded, float3(0.2126, 0.7152, 0.0722));
        encoded = luma + (encoded - luma) * constants.saturation;
    }
    if (constants.luminosity != 0.0) {
        const float3 endpoint =
            constants.luminosity > 0.0 ? float3(1.0, 1.0, 1.0) : float3(0.0, 0.0, 0.0);
        encoded = lerp(encoded, endpoint, saturate(abs(constants.luminosity)));
    }
    if (constants.noiseOpacity > 0.0) {
        const float scale = max(constants.noiseScale, 0.01);
        encoded += Grain(input.position.xy / scale) * (constants.noiseOpacity * kGrainGain);
    }
    color.rgb = pow(saturate(encoded), 2.2) * color.a;
    return color;
}
