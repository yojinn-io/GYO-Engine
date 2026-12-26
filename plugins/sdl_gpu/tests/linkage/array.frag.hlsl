// sdl_gpu.linkage_fixtures (array): refused: an array input the pixel shader does not read (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float3 m[2] : TEXCOORD1; float2 c : TEXCOORD3; };
Texture2D<float4> t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(V i) : SV_Target0 { return t.Sample(s, i.c); }
