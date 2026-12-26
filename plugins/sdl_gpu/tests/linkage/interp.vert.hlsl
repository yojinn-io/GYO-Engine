// sdl_gpu.linkage_fixtures (interp): a nointerpolation input the pixel shader does not read, between two it skips and reads (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; nointerpolation float2 b : TEXCOORD1; float2 c : TEXCOORD2; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.b = 2; o.c = 3; return o; }
