// 解析式 SDF 形状的通用着色器。
//
// 每个形状一个实例化四边形，在顶点着色器中由局部包围盒扩张而来。片段着色器
// 在形状局部空间求有符号距离，因此旋转与非均匀缩放都不会歪斜抗锯齿宽度：
// 距离场的梯度按像素度量。
//
// `SDF_KIND`、`MATERIAL_KIND` 与 `PAINT_KIND` 是特化常量，因此一条管线只持有
// 一个距离函数、一种画刷与一种绘制模式，批次之间不会混用。

[[vk::constant_id(0)]] const uint SDF_KIND = 0;      // 0 矩形，1 椭圆，2 凸多边形
[[vk::constant_id(1)]] const uint MATERIAL_KIND = 0; // 0 纯色，1 线性，2 径向，3 图像
[[vk::constant_id(2)]] const uint PAINT_KIND = 0;    // 0 填充，1 描边，2 边框

// 必须与 `src/render/api/instance.hpp` 中的 `jewel::render::InstanceData` 保持一致。
struct Instance {
    float4 localBounds;      // x、y、宽、高
    float4 radii;            // 左上、右上、右下、左下
    float4 smoothing;        // 顺序与 radii 相同
    float4 transform;        // m11、m12、m21、m22（列主序）
    float4 translation;      // dx、dy、不透明度、未使用
    float4 edges[8];         // 半平面：nx、ny、偏移、切线原点
    float4 stopColors[4];
    float4 stopOffsets;      // 由 `extra.w` 激活
    float4 axis;             // 线性：起点.xy、终点.xy；径向：中心.xy、半径.xy
    float4 extra;            // 径向焦点.xy、扩散、激活的色标数
    float4 stroke;           // 宽度、虚线段数、虚线偏移、标志
    float4 dashPattern;      // 实线段/空线段长度
    float4 borderWidths;     // 上、右、下、左
    float4 borderColors[4];  // 上、右、下、左
    float4 borderDashPattern[4]; // 上、右、下、左各自的虚线模式
    float4 borderDashInfo[4];    // 每条边：有效段数、相位、备用
    float edgeStarts[8];     // 每条多边形边起点处的累计弧长
    float4 metrics;          // x：轮廓周长
    float4 imageRect;        // 源矩形 u0、v0、u1、v1
    float4 imageScale;       // 拉伸缩放 xy、平铺方式、标志位
    float4 imageBreak;       // 九宫格目标断点 x1、x2、y1、y2
    float4 imageSource;      // 九宫格源断点 x1、x2、y1、y2
    float4 imageTransform;   // 画刷变换 m11、m12、m21、m22
    float4 imageOffset;      // 画刷平移 dx、dy、位图像素宽、高
    float4 sdfRect;          // 距离场贴图覆盖的局部 DIP 范围
    float4 sdfInfo;          // 距离场贴图：编码范围 DIP、纹素边长 DIP
    float4 strokeOffset;     // 描边中线相对轮廓的偏移（局部 DIP，正值外扩），yzw 备用
};

StructuredBuffer<Instance> instances : register(t0);
// 图像与距离场贴图共用一个纹理数组：本批采样哪一张由推送常量 `imageSlot` 决定，
// 因此切换图像不需要换描述符集，也不必换管线。
static const uint kMaxImages = 64;
[[vk::binding(3, 0)]] Texture2D<float4> images[kMaxImages] : register(t3);
[[vk::binding(4, 0)]] SamplerState imageSampler : register(s4);

struct PushConstants {
    // 两个轴上的 2 * dpiScale / 像素尺寸。
    float2 dipToNdc;
    // 抗锯齿边缘，单位 DIP，用于扩大四边形。
    float paddingDip;
    // 每个 DIP 对应的设备像素数。
    float dpiScale;
    // 本批采样的图像槽；只有图像与距离场材质读它。
    uint imageSlot;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

struct VSOutput {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation uint instance : TEXCOORD1;
    // 已按包围盒夹取的圆角半径：夹取只依赖实例，放进顶点着色器省掉每像素四次除法。
    nointerpolation float4 radii : TEXCOORD2;
};

static const float kPi = 3.14159265;
static const float kTwoPi = 6.28318531;

// --- 填充距离 ---------------------------------------------------------------

float4 clampRadii(float4 bounds, float4 radii) {
    const float width = max(bounds.z, 0.0);
    const float height = max(bounds.w, 0.0);
    float scale = 1.0;
    const float horizontalTop = radii.x + radii.y;
    const float horizontalBottom = radii.w + radii.z;
    const float verticalLeft = radii.x + radii.w;
    const float verticalRight = radii.y + radii.z;
    if (horizontalTop > 0.0) scale = min(scale, width / horizontalTop);
    if (horizontalBottom > 0.0) scale = min(scale, width / horizontalBottom);
    if (verticalLeft > 0.0) scale = min(scale, height / verticalLeft);
    if (verticalRight > 0.0) scale = min(scale, height / verticalRight);
    return radii * saturate(scale);
}

// 与 `jewel::detail::sdRoundedBox` 对应，包括半径夹取和
// 平滑使用的超椭圆圆角。`radii` 必须已按 `bounds` 夹取过（顶点着色器做一次），
// 因此这里不再出现每像素的除法。
float roundedBoxDistance(float2 p, float4 bounds, float4 radii, float4 smoothing) {
    if (bounds.z <= 0.0 || bounds.w <= 0.0) {
        return 1e20;
    }

    const bool left = p.x < bounds.x + bounds.z * 0.5;
    const bool top = p.y < bounds.y + bounds.w * 0.5;
    const float radius = left ? (top ? radii.x : radii.w) : (top ? radii.y : radii.z);
    const float smooth = left ? (top ? smoothing.x : smoothing.w) : (top ? smoothing.y : smoothing.z);

    const float qx = max(bounds.x - p.x, p.x - (bounds.x + bounds.z));
    const float qy = max(bounds.y - p.y, p.y - (bounds.y + bounds.w));
    const float x = qx + radius;
    const float y = qy + radius;
    const float cornerX = max(x, 0.0);
    const float cornerY = max(y, 0.0);

    const float exponent = 2.0 + 2.0 * saturate(smooth);
    float cornerDistance;
    if (exponent > 2.0001) {
        cornerDistance = pow(pow(cornerX, exponent) + pow(cornerY, exponent), 1.0 / exponent);
    } else {
        cornerDistance = sqrt(cornerX * cornerX + cornerY * cornerY);
    }
    return cornerDistance + min(max(x, y), 0.0) - radius;
}

// 与 `jewel::detail::sdEllipse` 对应。
float ellipseDistance(float2 p, float4 bounds) {
    const float2 radius = bounds.zw * 0.5;
    if (radius.x <= 0.0 || radius.y <= 0.0) {
        return 1e20;
    }
    const float2 q = p - (bounds.xy + radius);
    const float2 normalized = q / radius;
    const float k1 = length(normalized);
    if (k1 <= 1e-6) {
        return -min(radius.x, radius.y);
    }
    const float k2 = length(normalized / radius);
    return k1 * (k1 - 1.0) / max(k2, 1e-20);
}

// 凸多边形表示为其各外半平面的最大值。
float convexPolygonDistance(Instance inst, float2 p) {
    float distance = -1e20;
    [unroll]
    for (uint index = 0; index < 8; ++index) {
        const float4 edge = inst.edges[index];
        distance = max(distance, dot(p, edge.xy) - edge.z);
    }
    return distance;
}

// 距离场贴图：贴图覆盖 `sdfRect`，alpha 通道线性存放编码后的有符号距离。
// 解码与 `render::encodeDistance()` 对称：线性编码让双线性过滤直接插值距离本身，
// 直边在纹素之间不会产生周期性弯曲或厚度抖动。
float textureDistance(Instance inst, float2 p) {
    const float2 span = max(inst.sdfRect.zw, 1e-6);
    const float encoded =
        images[constants.imageSlot]
            .SampleLevel(imageSampler, (p - inst.sdfRect.xy) / span, 0.0)
            .a;
    return (encoded * 2.0 - 1.0) * inst.sdfInfo.x;
}

// 像素方框内的精确覆盖率：距离 `distance`（负值在形状内）与屏幕空间梯度
// `gradient` 给出局部法向。半平面投影到正方形像素上呈梯形分布，中段斜率由较长
// 轴的投影宽度决定，两端是角部三角形。若仍按 `length(gradient)` 做线性覆盖带，斜边
// 会因次像素相位不同而出现周期性的表观线宽抖动。
float pixelCoverage(float distance, float2 gradient) {
    const float gradientLengthSq = dot(gradient, gradient);
    if (!(gradientLengthSq > 1e-12)) {
        return distance < 0.0 ? 1.0 : 0.0;
    }
    const float invLength = rsqrt(gradientLengthSq);
    const float2 normal = abs(gradient) * invLength;
    const float a = max(normal.x, normal.y);
    const float b = min(normal.x, normal.y);
    const float halfSupport = (a + b) * 0.5;
    const float signedPixels = distance * invLength;
    if (signedPixels >= halfSupport) {
        return 0.0;
    }
    if (signedPixels <= -halfSupport) {
        return 1.0;
    }
    const float inside = -signedPixels;
    if (b <= 1e-6) {
        return saturate(0.5 + inside / a);
    }
    const float middle = (a - b) * 0.5;
    if (abs(inside) <= middle) {
        return 0.5 + inside / a;
    }
    if (inside > middle) {
        const float delta = halfSupport - inside;
        return 1.0 - delta * delta / (2.0 * a * b);
    }
    const float delta = halfSupport + inside;
    return delta * delta / (2.0 * a * b);
}

// 像素级有限差分在 SDF 的尖角或中轴处会跨过法向不连续处，把梯度幅值估大。
// 用实例变换恢复局部单位法向，再按该方向的实际缩放求正确幅值并封顶；旋转、非均匀
// 缩放与圆/路径 SDF 都不会因此向外渗出覆盖率。
float2 correctedCoverageGradient(Instance inst, float2 rawGradient, float dpiScale) {
    const float lengthSq = dot(rawGradient, rawGradient);
    if (!(lengthSq > 1e-12)) {
        return rawGradient;
    }
    const float rawLength = sqrt(lengthSq);
    const float2x2 localToWorld =
        float2x2(inst.transform.x, inst.transform.z, inst.transform.y, inst.transform.w);
    const float2 localNormal = normalize(mul(transpose(localToWorld), rawGradient));
    const float worldScale = max(length(mul(localToWorld, localNormal)), 1e-6);
    const float expected = 1.0 / max(dpiScale * worldScale, 1e-6);
    return rawLength > expected ? rawGradient * (expected / rawLength) : rawGradient;
}

float linearToSrgb(float value) {
    value = saturate(value);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * pow(value, 1.0 / 2.4) - 0.055;
}

float srgbToLinear(float value) {
    value = saturate(value);
    return value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4);
}

// 目标表面是 sRGB，而混合硬件在线性空间完成；若按几何覆盖率直接混合，亮色背景上
// 深色描边的半覆盖像素会被伽马编码抬亮，斜边的表观线宽随次像素相位周期性起伏。
// 对暗色前景按 sRGB 空间插值反推 alpha，使显示亮度与几何覆盖率一致。亮色前景在
// 暗色背景上伽马压缩较弱，保持线性覆盖即可。
float perceptualCoverage(float coverage, float3 foreground) {
    if (!(coverage > 0.0) || coverage >= 1.0) {
        return coverage;
    }
    const float linearLuma =
        dot(saturate(foreground), float3(0.2126, 0.7152, 0.0722));
    const float displayLuma = linearToSrgb(linearLuma);
    if (displayLuma >= 0.5) {
        return coverage;
    }
    const float targetDisplay = lerp(1.0, displayLuma, coverage);
    const float targetLinear = srgbToLinear(targetDisplay);
    const float span = linearLuma - 1.0;
    return abs(span) > 1e-5 ? saturate((targetLinear - 1.0) / span) : coverage;
}

float shapeDistance(Instance inst, float2 p, float4 radii) {
    if (SDF_KIND == 0) {
        return roundedBoxDistance(p, inst.localBounds, radii, inst.smoothing);
    }
    if (SDF_KIND == 1) {
        return ellipseDistance(p, inst.localBounds);
    }
    if (SDF_KIND == 3) {
        return textureDistance(inst, p);
    }
    return convexPolygonDistance(inst, p);
}

// --- 边框 -------------------------------------------------------------------

// 无论形状如何缩放，都让不随缩放变化的边框保持 DIP 宽度。
float4 scaledBorderWidths(Instance inst, float pixel) {
    const uint flags = (uint)inst.stroke.w;
    float4 widths = max(inst.borderWidths, 0.0);
    const float dipToLocal = constants.dpiScale * pixel;
    if ((flags & (1u << 1)) != 0) widths.x *= dipToLocal;
    if ((flags & (1u << 2)) != 0) widths.y *= dipToLocal;
    if ((flags & (1u << 3)) != 0) widths.z *= dipToLocal;
    if ((flags & (1u << 4)) != 0) widths.w *= dipToLocal;
    return widths;
}

float4 innerBorderBounds(Instance inst, float4 widths) {
    const float4 outer = inst.localBounds;
    return float4(outer.x + widths.w, outer.y + widths.x,
                  max(outer.z - widths.w - widths.y, 0.0),
                  max(outer.w - widths.x - widths.z, 0.0));
}

// 与 `jewel::BorderStyle::innerRadii` 对应：每个圆角按相邻两条边的宽度收缩，
// 使边框带在拐角处保持等厚。
float4 innerBorderRadii(Instance inst, float4 widths) {
    const float4 r = inst.radii;
    return float4(max(r.x - max(widths.w, widths.x), 0.0),
                  max(r.y - max(widths.y, widths.x), 0.0),
                  max(r.z - max(widths.y, widths.z), 0.0),
                  max(r.w - max(widths.w, widths.z), 0.0));
}

float innerBorderDistance(Instance inst, float2 p, float pixel) {
    const float4 widths = scaledBorderWidths(inst, pixel);
    const float4 bounds = innerBorderBounds(inst, widths);
    return roundedBoxDistance(p, bounds, clampRadii(bounds, innerBorderRadii(inst, widths)),
                             inst.smoothing);
}

// 选出片段所属的边。位于某条边上时只有一个轴超出内框；位于拐角时两个轴都超出，
// 此时较厚的一侧胜出，接缝因此落在两条边的斜接处。
// 选出片段所属的边：0 上、1 右、2 下、3 左。位于某条边上时只有一个轴超出内框；
// 位于拐角时两个轴都超出，此时较厚的一侧胜出，接缝因此落在两条边的斜接处。
uint borderEdge(Instance inst, float2 p, float pixel) {
    const float4 widths = scaledBorderWidths(inst, pixel);
    const float4 inner = innerBorderBounds(inst, widths);
    const float qx = max(inner.x - p.x, p.x - (inner.x + inner.z));
    const float qy = max(inner.y - p.y, p.y - (inner.y + inner.w));
    if (qx > qy) {
        // 左对应宽度索引 3，右对应 1。
        return p.x < inner.x + inner.z * 0.5 ? 3u : 1u;
    }
    // 上对应宽度索引 0，下对应 2。
    return p.y < inner.y + inner.w * 0.5 ? 0u : 2u;
}

// --- 轮廓弧长（虚线） -------------------------------------------------------

// 从左上圆角弧的末端开始顺时针计算。只有单一半径且无平滑的矩形会走到这里，
// 这一点由场景构建器保证。
float boxArcLength(Instance inst, float2 p) {
    const float4 b = inst.localBounds;
    const float r = clamp(inst.radii.x, 0.0, min(b.z, b.w) * 0.5);
    const float left = b.x;
    const float top = b.y;
    const float right = b.x + b.z;
    const float bottom = b.y + b.w;
    const float centreX = b.x + b.z * 0.5;
    const float centreY = b.y + b.w * 0.5;
    const float runX = max(b.z - 2.0 * r, 0.0);
    const float runY = max(b.w - 2.0 * r, 0.0);
    const float arc = 0.5 * kPi * r;

    const float afterTop = runX;
    const float afterTopRight = afterTop + arc;
    const float afterRight = afterTopRight + runY;
    const float afterBottomRight = afterRight + arc;
    const float afterBottom = afterBottomRight + runX;
    const float afterBottomLeft = afterBottom + arc;
    const float afterLeft = afterBottomLeft + runY;
    const float perimeter = afterLeft + arc;

    // 盒外为正：圆角区域是两个轴都超出内缩矩形的区域，
    // 这样即使半径为零，分区依然有效。
    const float qx = max(left - p.x, p.x - right);
    const float qy = max(top - p.y, p.y - bottom);

    if (qx > -r && qy > -r) {
        if (p.y < centreY) {
            if (p.x < centreX) {
                const float2 c = float2(left + r, top + r);
                return afterLeft + (atan2(p.y - c.y, p.x - c.x) + kPi) * r;
            }
            const float2 c = float2(right - r, top + r);
            return afterTop + (atan2(p.y - c.y, p.x - c.x) + 0.5 * kPi) * r;
        }
        if (p.x >= centreX) {
            const float2 c = float2(right - r, bottom - r);
            return afterRight + atan2(p.y - c.y, p.x - c.x) * r;
        }
        const float2 c = float2(left + r, bottom - r);
        return afterBottom + (atan2(p.y - c.y, p.x - c.x) - 0.5 * kPi) * r;
    }

    if (qx > qy) {
        // 左侧或右侧的直段。
        return p.x < centreX ? afterBottomLeft + clamp((bottom - r) - p.y, 0.0, runY)
                             : afterTopRight + clamp(p.y - (top + r), 0.0, runY);
    }
    // 顶部或底部的直段。
    return p.y < centreY ? clamp(p.x - (left + r), 0.0, runX)
                         : afterBottomRight + clamp((right - r) - p.x, 0.0, runX);
}

// 椭圆的弧长没有闭式解；这里用参数角并由周长缩放它，
// 因此虚线沿轮廓的长度会有轻微变化。
float ellipseArcLength(Instance inst, float2 p) {
    const float2 radius = max(inst.localBounds.zw * 0.5, 1e-6);
    const float2 normalized = (p - (inst.localBounds.xy + radius)) / radius;
    float angle = atan2(normalized.y, normalized.x) + 0.5 * kPi;
    angle = angle < 0.0 ? angle + kTwoPi : angle;
    return inst.metrics.x * (angle / kTwoPi);
}

// 遍历半平面：最大的线距离对应凸多边形最近的边，
// `edges[i].w` 是该边上切线参数的起点。
float polygonArcLength(Instance inst, float2 p) {
    float best = -1e20;
    float4 chosen = float4(0.0, 0.0, 1e20, 0.0);
    float begin = 0.0;
    float finish = 0.0;
    [unroll]
    for (uint index = 0; index < 8; ++index) {
        const float4 edge = inst.edges[index];
        if (dot(edge.xy, edge.xy) < 0.5) {
            continue;
        }
        const float plane = dot(p, edge.xy) - edge.z;
        if (plane > best) {
            best = plane;
            chosen = edge;
            begin = inst.edgeStarts[index];
            finish = index < 7 ? inst.edgeStarts[index + 1] : inst.metrics.x;
        }
    }
    const float2 tangent = float2(-chosen.y, chosen.x);
    const float along = dot(p, tangent) - chosen.w;
    return begin + clamp(along, 0.0, max(finish - begin, 0.0));
}

float boundaryArcLength(Instance inst, float2 p) {
    if (SDF_KIND == 0) {
        return boxArcLength(inst, p);
    }
    if (SDF_KIND == 1) {
        return ellipseArcLength(inst, p);
    }
    return polygonArcLength(inst, p);
}

// 虚线遮罩，取值 [0, 1]。参数直接来自实例，因此对相位做动画无需重建几何。
float dashCoverageFor(float4 pattern, uint runs, float offset, float arc, float step) {
    float period = 0.0;
    [unroll]
    for (uint index = 0; index < 4; ++index) {
        if (index < runs) {
            period += pattern[index];
        }
    }
    if (!(period > 0.0)) {
        return 1.0;
    }

    float phase = fmod(arc - offset, period);
    if (phase < 0.0) {
        phase += period;
    }

    bool on = true;
    float start = 0.0;
    [unroll]
    for (uint index = 0; index < 4; ++index) {
        if (index >= runs) {
            break;
        }
        const float finish = start + pattern[index];
        if (phase < finish) {
            const float edge = min(phase - start, finish - phase);
            return on ? saturate(0.5 + edge / step) : saturate(0.5 - edge / step);
        }
        start = finish;
        on = !on;
    }
    return 1.0;
}

// 沿轮廓的虚线遮罩。偏移量存放在实例中，因此对它做动画无需重建几何。
float dashCoverage(Instance inst, float2 p) {
    const float arc = boundaryArcLength(inst, p);
    // 沿轮廓方向一个像素对应的 DIP，用于段间过渡。
    const float step = max(length(float2(ddx(arc), ddy(arc))), 1e-6);
    const uint runs = (uint)clamp(inst.stroke.y, 0.0, 4.0);
    return dashCoverageFor(inst.dashPattern, runs, inst.stroke.z, arc, step);
}

// 单条边框边上的虚线遮罩。弧长从该边自己的起点起算（上 +x、右 +y、下 -x、左 -y），
// 因此四条边各有独立相位，改动一条不会牵动其余三条。
float borderDashCoverage(Instance inst, float2 p, uint edge) {
    const float4 info = inst.borderDashInfo[edge];
    const uint runs = (uint)clamp(info.x, 0.0, 4.0);
    if (runs == 0) {
        return 1.0;
    }
    const float4 b = inst.localBounds;
    float arc = 0.0;
    if (edge == 0) {
        arc = p.x - b.x;
    } else if (edge == 1) {
        arc = p.y - b.y;
    } else if (edge == 2) {
        arc = b.x + b.z - p.x;
    } else {
        arc = b.y + b.w - p.y;
    }
    const float step = max(length(float2(ddx(arc), ddy(arc))), 1e-6);
    return dashCoverageFor(inst.borderDashPattern[edge], runs, info.y, arc, step);
}

// --- 材质 -------------------------------------------------------------------

float applySpread(float t, float spread) {
    if (spread > 1.5) {
        const float folded = frac(t * 0.5);
        return folded < 0.5 ? folded * 2.0 : 2.0 - folded * 2.0;
    }
    if (spread > 0.5) {
        return frac(t);
    }
    return saturate(t);
}

float4 gradientColor(Instance inst, float t) {
    t = applySpread(t, inst.extra.z);
    const uint count = (uint)clamp(inst.extra.w, 1.0, 4.0);

    float4 color = inst.stopColors[0];
    float previous = inst.stopOffsets.x;
    if (t <= previous) {
        return color;
    }
    [unroll]
    for (uint index = 1; index < 4; ++index) {
        if (index >= count) {
            break;
        }
        const float offset = inst.stopOffsets[index];
        const float4 next = inst.stopColors[index];
        if (t <= offset) {
            const float span = max(offset - previous, 1e-6);
            return lerp(color, next, saturate((t - previous) / span));
        }
        color = next;
        previous = offset;
    }
    return color;
}

float2 toBrushSpace(Instance inst, float2 local) {
    return (local - inst.localBounds.xy) / max(inst.localBounds.zw, 1e-6);
}

// 九宫格的分段线性映射：目标 [0, t0] 对应源 [0, s0]，[t1, 1] 对应 [s1, 1]，中间拉伸。
float sliceAxis(float t, float t0, float t1, float s0, float s1) {
    if (t0 <= 0.0 && t1 >= 1.0) {
        return t;
    }
    if (t < t0) {
        return t0 > 0.0 ? s0 * (t / t0) : 0.0;
    }
    if (t > t1) {
        const float span = 1.0 - t1;
        return span > 0.0 ? 1.0 - (1.0 - s1) * ((1.0 - t) / span) : 1.0;
    }
    return s0 + (t - t0) / max(t1 - t0, 1e-6) * (s1 - s0);
}

// 图像材质：把目标局部坐标换算成源矩形内的 UV 再采样。拉伸适配、九宫格断点与
// 平铺方式都由压平期算好，这里只做算术。
float4 imageColor(Instance inst, float2 local) {
    const float2 t = toBrushSpace(inst, local);
    // 画刷变换作用在目标的归一化空间：镜像、旋转或平移采样位置。
    const float2 mapped = float2(inst.imageTransform.x * t.x + inst.imageTransform.z * t.y,
                                 inst.imageTransform.y * t.x + inst.imageTransform.w * t.y) +
                          inst.imageOffset.xy;
    // 拉伸适配：s 重新覆盖整幅图像。
    float2 s = 0.5 + (mapped - 0.5) * inst.imageScale.xy;
    const uint flags = (uint)inst.imageScale.w;
    if ((flags & 1u) != 0 && (s.x < 0.0 || s.x > 1.0 || s.y < 0.0 || s.y > 1.0)) {
        // 图像只占据目标的一部分，其余片元必须透明而不是拉长边缘像素。
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    s.x = sliceAxis(s.x, inst.imageBreak.x, inst.imageBreak.y, inst.imageSource.x,
                    inst.imageSource.y);
    s.y = sliceAxis(s.y, inst.imageBreak.z, inst.imageBreak.w, inst.imageSource.z,
                    inst.imageSource.w);

    const uint tile = (uint)inst.imageScale.z;
    if (tile == 1u) {
        s = frac(s);
    } else if (tile == 2u) {
        s = applySpread(s, 2.0);
    } else {
        s = saturate(s);
    }

    float2 uv = float2(lerp(inst.imageRect.x, inst.imageRect.z, s.x),
                       lerp(inst.imageRect.y, inst.imageRect.w, s.y));
    if ((flags & 2u) != 0) {
        // 采样器是线性过滤的，把 UV 对齐到纹素中心即得到最近邻。
        const float2 size = max(float2(inst.imageOffset.z, inst.imageOffset.w), 1.0);
        uv = (floor(uv * size) + 0.5) / size;
    }
    // 纹理是 sRGB 直通 alpha，采样结果已是线性值，色调直接乘上去。
    return images[constants.imageSlot].SampleLevel(imageSampler, uv, 0) * inst.stopColors[0];
}

float4 materialColor(Instance inst, float2 local) {
    if (MATERIAL_KIND == 0) {
        return inst.stopColors[0];
    }
    if (MATERIAL_KIND == 3) {
        return imageColor(inst, local);
    }
    const float2 normalized = toBrushSpace(inst, local);
    if (MATERIAL_KIND == 1) {
        const float2 axis = inst.axis.zw - inst.axis.xy;
        const float t = dot(normalized - inst.axis.xy, axis) / max(dot(axis, axis), 1e-12);
        return gradientColor(inst, t);
    }

    // 双中心径向渐变：参数是沿焦点射线的距离，
    // 再除以到单位圆的距离。
    const float2 radius = max(inst.axis.zw, 1e-6);
    const float2 focal = (inst.extra.xy - inst.axis.xy) / radius;
    const float2 directionToPoint = (normalized - inst.axis.xy) / radius - focal;
    const float distanceToFocal = length(directionToPoint);
    float t = 1.0;
    if (distanceToFocal > 1e-6) {
        const float2 direction = directionToPoint / distanceToFocal;
        const float b = dot(focal, direction);
        const float discriminant = b * b - dot(focal, focal) + 1.0;
        const float solution = -b + sqrt(max(discriminant, 0.0));
        t = solution > 1e-6 ? distanceToFocal / solution : 1.0;
    } else {
        t = 0.0;
    }
    return gradientColor(inst, t);
}

// --- 入口 -------------------------------------------------------------------

[shader("vertex")]
VSOutput VSMain(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    const Instance inst = instances[instanceId];

    // 覆盖四边形的三角形带：局部 UV 空间中的 (0,0)、(1,0)、(0,1)、(1,1)。
    const float2 corner = float2(vertexId & 1u, (vertexId >> 1u) & 1u);

    // 四边形按几个设备像素外扩，避免抗锯齿边缘被裁掉，再加上会超出轮廓的
    // 半个描边宽度。取最小的轴缩放，使外扩量偏保守。
    const float2 scale = float2(length(inst.transform.xy), length(inst.transform.zw));
    const float minScale = max(min(scale.x, scale.y), 1e-4);
    float strokeExtent = 0.0;
    if (PAINT_KIND == 1) {
        // 描边带的外沿 = 中线偏移 + 半个线宽，两者都可能落在轮廓之外。
        strokeExtent = inst.stroke.x * 0.5 + max(inst.strokeOffset.x, 0.0);
        if ((uint)inst.stroke.w & 1u) {
            strokeExtent /= minScale;
        }
    } else if (PAINT_KIND == 3) {
        // 阴影的过渡半径以场景 DIP 给出，换算到局部空间后整个半径都要覆盖。
        strokeExtent = inst.stroke.x / minScale;
    }
    const float2 padding = constants.paddingDip / minScale + strokeExtent;

    const float2 local = inst.localBounds.xy + corner * inst.localBounds.zw +
                         (corner * 2.0 - 1.0) * padding;
    const float2 world = float2(inst.transform.x * local.x + inst.transform.z * local.y,
                                inst.transform.y * local.x + inst.transform.w * local.y) +
                         inst.translation.xy;

    VSOutput output;
    // Vulkan 裁剪空间的 y 轴向下，与场景空间一致，
    // 因此四边形只需缩放与平移即可映射。
    output.position = float4(world * constants.dipToNdc + float2(-1.0, -1.0), 0.0, 1.0);
    output.local = local;
    output.instance = instanceId;
    output.radii = clampRadii(inst.localBounds, inst.radii);
    return output;
}

// 阴影覆盖率：形状剪影之外按过渡半径二次衰减到 0。
//
// 距离在局部空间，`pixel` 把它换算成设备像素，因此过渡宽度与缩放、旋转无关。
// 剪影内部（距离为负）返回 1：阴影是实心的落影，轮廓以内的裁剪由片元着色器
// 单独用控件自身的距离场完成，不能在这里挖空——那样阴影就成了一个随偏移平移的
// 空心环。
float shadowCoverage(float distance, float pixel, float blurDip, float dpiScale) {
    const float blurPixels = max(blurDip * dpiScale, 0.5);
    const float t = saturate(max(distance, 0.0) / (blurPixels * pixel));
    return (1.0 - t) * (1.0 - t);
}

[shader("pixel")]
float4 PSMain(VSOutput input) : SV_Target {
    const Instance inst = instances[input.instance];
    const float2 p = input.local;

    const float sd = shapeDistance(inst, p, input.radii);
    // 距离场的屏幕空间梯度同时驱动覆盖带与不随缩放的描边宽度，
    // 因此旋转与非均匀缩放都能保持正确。
    const float2 sdGradient = float2(ddx(sd), ddy(sd));
    const float2 coverageGradient =
        correctedCoverageGradient(inst, sdGradient, constants.dpiScale);
    const float pixel = max(length(sdGradient), 1e-6);

    if (PAINT_KIND == 3) {
        // 实例平移已经带上偏移，`p` 因此落在影子的坐标系里：`sd` 就是平移后剪影的距离，
        // 负责衰减；控件自身的距离要把 `p` 搬回控件那里（`p + localOffset`）再求，只用来
        // 裁掉轮廓以内的部分，半透明填充不会把阴影透在下面。
        const float2x2 basis = float2x2(inst.transform.x, inst.transform.z, inst.transform.y,
                                       inst.transform.w);
        const float det = basis[0][0] * basis[1][1] - basis[0][1] * basis[1][0];
        const float2 localOffset =
            abs(det) > 1e-8
                ? mul(float2x2(basis[1][1], -basis[0][1], -basis[1][0], basis[0][0]) / det,
                      inst.stroke.yz)
                : float2(0.0, 0.0);
        const float silhouette = shadowCoverage(sd, pixel, inst.stroke.x, constants.dpiScale);
        const float body = saturate(0.5 - shapeDistance(inst, p + localOffset, input.radii) / pixel);
        const float shadow = silhouette * (1.0 - body);
        if (shadow <= 0.0) {
            return float4(0.0, 0.0, 0.0, 0.0);
        }
        const float4 tint = materialColor(inst, p);
        return float4(tint.rgb, tint.a * shadow * inst.translation.z);
    }

    float distance = sd;
    float2 distanceGradient = coverageGradient;
    if (PAINT_KIND == 1) {
        float halfWidth = inst.stroke.x * 0.5;
        if ((uint)inst.stroke.w & 1u) {
            halfWidth *= constants.dpiScale * pixel;
        }
        // 中线偏移：把轮廓整体当成"向外挪了 offset"的形状，等宽带于是落在轮廓外面
        // （正值）或里面（负值）。偏移按与线宽相同的口径换算到局部空间。
        float offset = inst.strokeOffset.x;
        if ((uint)inst.stroke.w & 1u) {
            offset *= constants.dpiScale * pixel;
        }
        distance = abs(sd - offset) - halfWidth;
        distanceGradient = (sd >= offset ? 1.0 : -1.0) * coverageGradient;
    } else if (PAINT_KIND == 2) {
        const float inner = innerBorderDistance(inst, p, pixel);
        const float innerDistance = -inner;
        const float2 innerGradient = -correctedCoverageGradient(
            inst, float2(ddx(inner), ddy(inner)), constants.dpiScale);
        if (innerDistance > sd) {
            distance = innerDistance;
            distanceGradient = innerGradient;
        }
    }

    float coverage = pixelCoverage(distance, distanceGradient);
    uint edge = 0;
    if (PAINT_KIND == 2) {
        edge = borderEdge(inst, p, pixel);
        const float dash = borderDashCoverage(inst, p, edge);
        const bool hasFill = ((uint)inst.stroke.w & 32u) != 0;
        if (hasFill) {
            // 填充与边框共享同一次外轮廓覆盖率：边框带区域按边框/填充的叠放顺序
            // 计算颜色，区域之外仍是填充；圆角抗锯齿边缘因此只乘一次外轮廓覆盖率，
            // 不再把填充与边框各自的覆盖率叠成发白的高 alpha 边。
            const float outerCoverage = pixelCoverage(sd, coverageGradient);
            const float borderArea = min(coverage * dash, outerCoverage);
            const float4 fill = materialColor(inst, p);
            const float4 border = inst.borderColors[edge];
            const float fillWeight = outerCoverage * fill.a;
            const float borderWeight = borderArea * border.a;
            const float alpha = fillWeight + borderWeight * (1.0 - fill.a);
            if (alpha <= 0.0) {
                return float4(0.0, 0.0, 0.0, 0.0);
            }
            const float3 premul = fill.rgb * (fillWeight - borderWeight * fill.a) +
                                  border.rgb * borderWeight;
            return float4(premul / alpha, alpha * inst.translation.z);
        }
        coverage *= dash;
    } else if (inst.stroke.y > 0.0) {
        coverage *= dashCoverage(inst, p);
    }
    if (coverage <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }

    const float4 color =
        PAINT_KIND == 2 ? inst.borderColors[edge] : materialColor(inst, p);
    if (MATERIAL_KIND != 3) {
        coverage = perceptualCoverage(coverage, color.rgb);
    }
    // 直通 alpha 输出：混合单元会应用 `src.a`。
    return float4(color.rgb, color.a * coverage * inst.translation.z);
}
