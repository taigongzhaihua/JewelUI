// Fullscreen clear pass: one oversized triangle covering the whole viewport,
// painted with the frame clear colour from a push constant.

struct PushConstants {
    float4 clearColor;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

struct ClearVSOutput {
    float4 position : SV_Position;
};

[shader("vertex")]
ClearVSOutput ClearVS(uint vertexId : SV_VertexID) {
    // (0,0), (2,0), (0,2) in UV space: one triangle that covers the viewport.
    const float2 corner = float2((vertexId << 1u) & 2u, vertexId & 2u);
    ClearVSOutput output;
    output.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
    return output;
}

[shader("pixel")]
float4 ClearPS(ClearVSOutput input) : SV_Target {
    return constants.clearColor;
}
