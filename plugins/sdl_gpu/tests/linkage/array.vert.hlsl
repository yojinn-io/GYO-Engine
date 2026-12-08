// sdl_gpu.linkage_fixtures (array): refused: an array input the pixel shader does not read (v8-arch-gyo2-d3d12-pipeline T1b).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float3 m[2] : TEXCOORD1; float2 c : TEXCOORD3; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.m[0] = 2; o.m[1] = 2; o.c = 3; return o; }
