// sdl_gpu.linkage_fixtures (ints): integer inputs (int2, uint3; flat) the pixel shader does not read (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; nointerpolation int2 a : TEXCOORD0; nointerpolation uint3 b : TEXCOORD1; float2 c : TEXCOORD2; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.b = 2; o.c = 3; return o; }
