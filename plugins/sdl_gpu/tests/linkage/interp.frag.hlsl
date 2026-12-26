// sdl_gpu.linkage_fixtures (interp): a nointerpolation input the pixel shader does not read, between two it skips and reads (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; nointerpolation float2 b : TEXCOORD1; float2 c : TEXCOORD2; };
Texture2D<float4> t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(V i) : SV_Target0 { return t.Sample(s, i.c); }
