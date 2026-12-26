cbuffer U : register(b0, space1) { float4x4 mvp; };
struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
Out main(float2 p : TEXCOORD0, float2 uv : TEXCOORD1) {
    Out o; o.pos = mul(mvp, float4(p, 0, 1)); o.uv = uv; return o;
}
