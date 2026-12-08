// sdl_gpu.linkage_fixtures (posface): values the pixel shader makes itself (SV_IsFrontFace, SV_SampleIndex) beside SV_Position, the only input it reads (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float4 c : TEXCOORD1; };
float4 main(V i, bool f : SV_IsFrontFace, uint sx : SV_SampleIndex) : SV_Target0 { return i.p * (f ? 1 : 2) + sx; }
