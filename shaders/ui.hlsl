// Uber shader for analytic SDF shapes.
//
// One instanced quad per shape, expanded in the vertex shader from the local
// bounding box. The fragment shader evaluates the signed distance in the shape's
// local space, so rotation and non-uniform scale never skew the anti-aliasing
// width: the gradient of the distance field is measured per pixel.
//
// SDF_KIND and MATERIAL_KIND are specialization constants, so a pipeline holds
// exactly one distance function and one paint. Batches never mix kinds.

[[vk::constant_id(0)]] const uint SDF_KIND = 0;      // 0 box, 1 ellipse, 2 convex polygon
[[vk::constant_id(1)]] const uint MATERIAL_KIND = 0; // 0 solid, 1 linear, 2 radial

// Must match jewel::render::InstanceData in src/render/api/instance.hpp.
struct Instance {
    float4 localBounds;   // x, y, width, height
    float4 radii;         // top left, top right, bottom right, bottom left
    float4 smoothing;     // same order as radii
    float4 transform;     // m11, m12, m21, m22 (column major)
    float4 translation;   // dx, dy, opacity, unused
    float4 edges[8];      // convex half planes: nx, ny, offset, unused
    float4 stopColors[4];
    float4 stopOffsets;   // activated through extra.w
    float4 axis;          // linear: start.xy, end.xy; radial: centre.xy, radius.xy
    float4 extra;         // radial focal.xy, spread, active stop count
};

StructuredBuffer<Instance> instances : register(t0);

struct PushConstants {
    // The push constant carries `2 * dpiScale / pixelExtent` for both axes.
    float2 dipToNdc;
    // Anti-aliasing fringe in DIP, used to grow the quad.
    float paddingDip;
    float unused;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

struct VSOutput {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation uint instance : TEXCOORD1;
};

float4 clampRadii(Instance inst) {
    const float width = max(inst.localBounds.z, 0.0);
    const float height = max(inst.localBounds.w, 0.0);
    float scale = 1.0;
    const float horizontalTop = inst.radii.x + inst.radii.y;
    const float horizontalBottom = inst.radii.w + inst.radii.z;
    const float verticalLeft = inst.radii.x + inst.radii.w;
    const float verticalRight = inst.radii.y + inst.radii.z;
    if (horizontalTop > 0.0) scale = min(scale, width / horizontalTop);
    if (horizontalBottom > 0.0) scale = min(scale, width / horizontalBottom);
    if (verticalLeft > 0.0) scale = min(scale, height / verticalLeft);
    if (verticalRight > 0.0) scale = min(scale, height / verticalRight);
    return inst.radii * saturate(scale);
}

// Mirrors jewel::detail::sdRoundedBox, including the radii clamp and the
// superellipse corners used by smoothing.
float sdRoundedBox(Instance inst, float2 p) {
    const float4 bounds = inst.localBounds;
    if (bounds.z <= 0.0 || bounds.w <= 0.0) {
        return 1e20;
    }
    const float4 radii = clampRadii(inst);

    const bool left = p.x < bounds.x + bounds.z * 0.5;
    const bool top = p.y < bounds.y + bounds.w * 0.5;
    const float radius = left ? (top ? radii.x : radii.w) : (top ? radii.y : radii.z);
    const float smoothing = left ? (top ? inst.smoothing.x : inst.smoothing.w)
                                 : (top ? inst.smoothing.y : inst.smoothing.z);

    const float qx = max(bounds.x - p.x, p.x - (bounds.x + bounds.z));
    const float qy = max(bounds.y - p.y, p.y - (bounds.y + bounds.w));
    const float x = qx + radius;
    const float y = qy + radius;
    const float cornerX = max(x, 0.0);
    const float cornerY = max(y, 0.0);

    const float exponent = 2.0 + 2.0 * saturate(smoothing);
    float cornerDistance;
    if (exponent > 2.0001) {
        cornerDistance = pow(pow(cornerX, exponent) + pow(cornerY, exponent), 1.0 / exponent);
    } else {
        cornerDistance = sqrt(cornerX * cornerX + cornerY * cornerY);
    }
    return cornerDistance + min(max(x, y), 0.0) - radius;
}

// Mirrors jewel::detail::sdEllipse.
float sdEllipse(Instance inst, float2 p) {
    const float4 bounds = inst.localBounds;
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
float sdConvexPolygon(Instance inst, float2 p) {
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
        return sdRoundedBox(inst, p);
    }
    if (SDF_KIND == 1) {
        return sdEllipse(inst, p);
    }
    return sdConvexPolygon(inst, p);
}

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

[shader("vertex")]
VSOutput VSMain(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    const Instance inst = instances[instanceId];

    // Triangle strip over the quad: (0,0), (1,0), (0,1), (1,1) in local UV space.
    const float2 corner = float2(vertexId & 1u, (vertexId >> 1u) & 1u);

    // The quad grows by a couple of device pixels so anti-aliased edges are never
    // cut off. The smallest axis scale keeps the fringe conservative.
    const float2 scale = float2(length(inst.transform.xy), length(inst.transform.zw));
    const float minScale = max(min(scale.x, scale.y), 1e-4);
    const float2 padding = constants.paddingDip / minScale;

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

    const float distance = shapeDistance(inst, input.local);
    // Screen space gradient of the distance field: 1 / |grad| is the width of one
    // pixel in shape space, which keeps the coverage band one pixel wide under
    // rotation, skew and non-uniform scale.
    const float width = max(length(float2(ddx(distance), ddy(distance))), 1e-6);
    const float coverage = saturate(0.5 - distance / width);

    const float4 color = materialColor(inst, input.local);
    // Straight-alpha output: the blend unit applies `src.a`.
    return float4(color.rgb, color.a * coverage * inst.translation.z);
}
