// 全屏清屏通道：一个覆盖整个视口的大三角形，用推送常量中的帧清屏色填充。

struct PushConstants {
    float4 clearColor;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> constants;

struct ClearVSOutput {
    float4 position : SV_Position;
};

[shader("vertex")]
ClearVSOutput ClearVS(uint vertexId : SV_VertexID) {
    // UV 空间中的 (0,0)、(2,0)、(0,2)：一个覆盖视口的三角形。
    const float2 corner = float2((vertexId << 1u) & 2u, vertexId & 2u);
    ClearVSOutput output;
    output.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
    return output;
}

[shader("pixel")]
float4 ClearPS(ClearVSOutput input) : SV_Target {
    return constants.clearColor;
}
