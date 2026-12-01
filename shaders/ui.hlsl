// Uber shader for analytic SDF shapes.
//
// One instanced quad per shape, expanded in the vertex shader from the local
// bounding box. The fragment shader evaluates the signed distance in the shape's
// local space, so rotation and non-uniform scale never skew the anti-aliasing
// width: the gradient of the distance field is measured per pixel.
//
// SDF_KIND, MATERIAL_KIND and PAINT_KIND are specialization constants, so a
// pipeline holds exactly one distance function, one paint and one paint mode.
// Batches never mix them.

[[vk::constant_id(0)]] const uint SDF_KIND = 0;      // 0 box, 1 ellipse, 2 convex polygon
[[vk::constant_id(1)]] const uint MATERIAL_KIND = 0; // 0 solid, 1 linear, 2 radial
[[vk::constant_id(2)]] const uint PAINT_KIND = 0;    // 0 fill, 1 stroke, 2 border

// Must match jewel::render::InstanceData in src/render/api/instance.hpp.
struct Instance {
    float4 localBounds;      // x, y, width, height
    float4 radii;            // top left, top right, bottom right, bottom left
    float4 smoothing;        // same order as radii
    float4 transform;        // m11, m12, m21, m22 (column major)
    float4 translation;      // dx, dy, opacity, unused
    float4 edges[8];         // half planes: nx, ny, offset, tangent origin
    float4 stopColors[4];
    float4 stopOffsets;      // activated through extra.w
    float4 axis;             // linear: start.xy, end.xy; radial: centre.xy, radius.xy
    float4 extra;            // radial focal.xy, spread, active stop count
    float4 stroke;           // width, dash run count, dash offset, flags
    float4 dashPattern;      // on/off runs
    float4 borderWidths;     // top, right, bottom, left
    float4 borderColors[4];  // top, right, bottom, left
    float edgeStarts[8];     // cumulative arc length at each polygon edge start
    float4 metrics;          // x: outline perimeter
};

StructuredBuffer<Instance> instances : register(t0);

struct PushConstants {
    // 2 * dpiScale / pixel extent for both axes.
    float2 dipToNdc;
    // Anti-aliasing fringe in DIP, used to grow the quad.
    float paddingDip;
    // Device pixels per DIP.
    float dpiScale;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

struct VSOutput {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation uint instance : TEXCOORD1;
};

static const float kPi = 3.14159265;
static const float kTwoPi = 6.28318531;

// --- Fill distances ---------------------------------------------------------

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

// Mirrors jewel::detail::sdRoundedBox, including the radii clamp and the
// superellipse corners used by smoothing.
float roundedBoxDistance(float2 p, float4 bounds, float4 radiiIn, float4 smoothing) {
    if (bounds.z <= 0.0 || bounds.w <= 0.0) {
        return 1e20;
    }
    const float4 radii = clampRadii(bounds, radiiIn);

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

// Mirrors jewel::detail::sdEllipse.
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

// Convex polygon as the maximum of its outward half planes.
float convexPolygonDistance(Instance inst, float2 p) {
    float distance = -1e20;
    [unroll]
    for (uint index = 0; index < 8; ++index) {
        const float4 edge = inst.edges[index];
        distance = max(distance, dot(p, edge.xy) - edge.z);
    }
    return distance;
}

float shapeDistance(Instance inst, float2 p) {
    if (SDF_KIND == 0) {
        return roundedBoxDistance(p, inst.localBounds, inst.radii, inst.smoothing);
    }
    if (SDF_KIND == 1) {
        return ellipseDistance(p, inst.localBounds);
    }
    return convexPolygonDistance(inst, p);
}

// --- Border -----------------------------------------------------------------

// Keeps a non-scaling edge at its DIP width no matter how the shape is scaled.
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

// Mirrors jewel::BorderStyle::innerRadii: each corner shrinks by its two adjacent
// edge widths, which keeps the band a constant thickness around the corner.
float4 innerBorderRadii(Instance inst, float4 widths) {
    const float4 r = inst.radii;
    return float4(max(r.x - max(widths.w, widths.x), 0.0),
                  max(r.y - max(widths.y, widths.x), 0.0),
                  max(r.z - max(widths.y, widths.z), 0.0),
                  max(r.w - max(widths.w, widths.z), 0.0));
}

float innerBorderDistance(Instance inst, float2 p, float pixel) {
    const float4 widths = scaledBorderWidths(inst, pixel);
    return roundedBoxDistance(p, innerBorderBounds(inst, widths), innerBorderRadii(inst, widths),
                             inst.smoothing);
}

// Picks the edge that owns a fragment. Along a side only one axis is outside the
// inner box; in a corner both are, and the thicker side wins, which puts the seam
// on the mitre between the two edges.
float4 borderColor(Instance inst, float2 p, float pixel) {
    const float4 widths = scaledBorderWidths(inst, pixel);
    const float4 inner = innerBorderBounds(inst, widths);
    const float qx = max(inner.x - p.x, p.x - (inner.x + inner.z));
    const float qy = max(inner.y - p.y, p.y - (inner.y + inner.w));
    if (qx > qy) {
        // Left is width index 3, right is 1.
        return p.x < inner.x + inner.z * 0.5 ? inst.borderColors[3] : inst.borderColors[1];
    }
    // Top is width index 0, bottom is 2.
    return p.y < inner.y + inner.w * 0.5 ? inst.borderColors[0] : inst.borderColors[2];
}

// --- Outline arc length (dashes) --------------------------------------------

// Clockwise from the end of the top-left corner arc. Only boxes with one radius
// and no smoothing get here, which the scene builder guarantees.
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

    // Positive outside the box: the corner region is where both axes are outside
    // the inset rectangle, which keeps the partition valid for a zero radius.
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
        // Left or right run.
        return p.x < centreX ? afterBottomLeft + clamp((bottom - r) - p.y, 0.0, runY)
                             : afterTopRight + clamp(p.y - (top + r), 0.0, runY);
    }
    // Top or bottom run.
    return p.y < centreY ? clamp(p.x - (left + r), 0.0, runX)
                         : afterBottomRight + clamp((right - r) - p.x, 0.0, runX);
}

// Ellipses have no closed form for arc length; the parameter angle is used and the
// perimeter scales it, so dashes vary slightly in length along the outline.
float ellipseArcLength(Instance inst, float2 p) {
    const float2 radius = max(inst.localBounds.zw * 0.5, 1e-6);
    const float2 normalized = (p - (inst.localBounds.xy + radius)) / radius;
    float angle = atan2(normalized.y, normalized.x) + 0.5 * kPi;
    angle = angle < 0.0 ? angle + kTwoPi : angle;
    return inst.metrics.x * (angle / kTwoPi);
}

// Walks the half planes: the largest line distance is the closest edge of a convex
// polygon, and edges[i].w is the origin of the tangent parameter on that edge.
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

// Dash mask in [0, 1]. The offset lives in the instance, so animating it never
// rebuilds geometry.
float dashCoverage(Instance inst, float2 p) {
    const float arc = boundaryArcLength(inst, p);
    // One pixel expressed in DIP along the outline, for the run transitions.
    const float step = max(length(float2(ddx(arc), ddy(arc))), 1e-6);
    const uint runs = (uint)clamp(inst.stroke.y, 0.0, 4.0);

    float period = 0.0;
    [unroll]
    for (uint index = 0; index < 4; ++index) {
        if (index < runs) {
            period += inst.dashPattern[index];
        }
    }
    if (!(period > 0.0)) {
        return 1.0;
    }

    float phase = fmod(arc - inst.stroke.z, period);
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
        const float finish = start + inst.dashPattern[index];
        if (phase < finish) {
            const float edge = min(phase - start, finish - phase);
            return on ? saturate(0.5 + edge / step) : saturate(0.5 - edge / step);
        }
        start = finish;
        on = !on;
    }
    return 1.0;
}

// --- Materials --------------------------------------------------------------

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

float4 materialColor(Instance inst, float2 local) {
    if (MATERIAL_KIND == 0) {
        return inst.stopColors[0];
    }
    const float2 normalized = toBrushSpace(inst, local);
    if (MATERIAL_KIND == 1) {
        const float2 axis = inst.axis.zw - inst.axis.xy;
        const float t = dot(normalized - inst.axis.xy, axis) / max(dot(axis, axis), 1e-12);
        return gradientColor(inst, t);
    }

    // Two-centre radial gradient: the parameter is the distance along the ray
    // from the focal point, divided by the distance to the unit circle.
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

// --- Entry points -----------------------------------------------------------

[shader("vertex")]
VSOutput VSMain(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    const Instance inst = instances[instanceId];

    // Triangle strip over the quad: (0,0), (1,0), (0,1), (1,1) in local UV space.
    const float2 corner = float2(vertexId & 1u, (vertexId >> 1u) & 1u);

    // The quad grows by a couple of device pixels so anti-aliased edges are never
    // cut off, plus half the stroke width, which reaches outside the outline. The
    // smallest axis scale keeps the fringe conservative.
    const float2 scale = float2(length(inst.transform.xy), length(inst.transform.zw));
    const float minScale = max(min(scale.x, scale.y), 1e-4);
    float strokeExtent = 0.0;
    if (PAINT_KIND == 1) {
        strokeExtent = inst.stroke.x * 0.5;
        if ((uint)inst.stroke.w & 1u) {
            strokeExtent /= minScale;
        }
    }
    const float2 padding = constants.paddingDip / minScale + strokeExtent;

    const float2 local = inst.localBounds.xy + corner * inst.localBounds.zw +
                         (corner * 2.0 - 1.0) * padding;
    const float2 world = float2(inst.transform.x * local.x + inst.transform.z * local.y,
                                inst.transform.y * local.x + inst.transform.w * local.y) +
                         inst.translation.xy;

    VSOutput output;
    // Vulkan clip space has y pointing down, like scene space, so the quad maps
    // with a plain scale and offset.
    output.position = float4(world * constants.dipToNdc + float2(-1.0, -1.0), 0.0, 1.0);
    output.local = local;
    output.instance = instanceId;
    return output;
}

[shader("pixel")]
float4 PSMain(VSOutput input) : SV_Target {
    const Instance inst = instances[input.instance];
    const float2 p = input.local;

    const float sd = shapeDistance(inst, p);
    // Screen space gradient of the distance field drives both the coverage band and
    // the non-scaling stroke width, so rotation and non-uniform scale stay correct.
    const float pixel = max(length(float2(ddx(sd), ddy(sd))), 1e-6);

    float distance;
    if (PAINT_KIND == 1) {
        float halfWidth = inst.stroke.x * 0.5;
        if ((uint)inst.stroke.w & 1u) {
            halfWidth *= constants.dpiScale * pixel;
        }
        distance = abs(sd) - halfWidth;
    } else if (PAINT_KIND == 2) {
        distance = max(sd, -innerBorderDistance(inst, p, pixel));
    } else {
        distance = sd;
    }

    float coverage = saturate(0.5 - distance / pixel);
    if (PAINT_KIND != 2 && inst.stroke.y > 0.0) {
        coverage *= dashCoverage(inst, p);
    }
    if (coverage <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }

    const float4 color =
        PAINT_KIND == 2 ? borderColor(inst, p, pixel) : materialColor(inst, p);
    // Straight-alpha output: the blend unit applies `src.a`.
    return float4(color.rgb, color.a * coverage * inst.translation.z);
}
