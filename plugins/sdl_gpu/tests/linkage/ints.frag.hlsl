// sdl_gpu.linkage_fixtures (ints): integer inputs (int2, uint3; flat) the pixel shader does not read (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; nointerpolation int2 a : TEXCOORD0; nointerpolation uint3 b : TEXCOORD1; float2 c : TEXCOORD2; };
Texture2D<float4> t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(V i) : SV_Target0 { return t.Sample(s, i.c); }
