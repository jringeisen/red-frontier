void main(float4 sp : SV_Position, float3 wp : TEXCOORD0, float3 n : TEXCOORD1, float4 color : TEXCOORD2, float4 mat : TEXCOORD3, float3 tint : TEXCOORD4, float3 lp : TEXCOORD5, float3 ln : TEXCOORD6, float4 ex : TEXCOORD7) {
    if (lp.y > ex.x) discard;
}
