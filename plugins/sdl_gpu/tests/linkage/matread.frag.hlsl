// sdl_gpu.linkage_fixtures (matread): refused: a matrix input the pixel shader reads (a declared input is not a 32-bit scalar or vector) (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float3x3 m : TEXCOORD1; float2 c : TEXCOORD4; };
float4 main(V i) : SV_Target0 { return float4(mul(i.m, float3(i.c, 1)), 1); }
