// sdl_gpu.linkage_fixtures (clip): a vertex shader that also writes SV_ClipDistance, which the pixel shader does not declare (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float2 c : TEXCOORD1; float cd : SV_ClipDistance0; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.c = 3; o.cd = 1; return o; }
