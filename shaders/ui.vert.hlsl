cbuffer U : register(b0, space1) { float4 u; };
struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 color : TEXCOORD1; };
Out main(float2 p : TEXCOORD0, float2 uv : TEXCOORD1, float4 color : TEXCOORD2) {
    Out o; o.pos = float4(p.x * u.x * 2.0 - 1.0, 1.0 - p.y * u.y * 2.0, 0, 1); o.uv = uv; o.color = color; return o;
}
