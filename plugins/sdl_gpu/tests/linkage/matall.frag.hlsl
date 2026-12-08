// sdl_gpu.linkage_fixtures (matall): a matrix input among others, every one read: nothing to put back, so the tool leaves it as DXC made it (v8-arch-gyo2-d3d12-pipeline review M2).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float3x3 m : TEXCOORD1; float2 c : TEXCOORD4; };
float4 main(V i) : SV_Target0 { return float4(mul(i.m, float3(i.c, 1)) + i.a.x, 1); }
