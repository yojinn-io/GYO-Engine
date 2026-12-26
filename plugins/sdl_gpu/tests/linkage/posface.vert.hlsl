// sdl_gpu.linkage_fixtures (posface): values the pixel shader makes itself (SV_IsFrontFace, SV_SampleIndex) beside SV_Position, the only input it reads (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float4 c : TEXCOORD1; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.c = 3; return o; }
