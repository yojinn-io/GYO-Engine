// sdl_gpu.linkage_fixtures (clip): a vertex shader that also writes SV_ClipDistance, which the pixel shader does not declare (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float2 c : TEXCOORD1; float cd : SV_ClipDistance0; };
Texture2D<float4> t : register(t0, space2); SamplerState s : register(s0, space2);
float4 main(float4 p : SV_Position, float2 a : TEXCOORD0, float2 c : TEXCOORD1) : SV_Target0 { return t.Sample(s, c) + p; }
