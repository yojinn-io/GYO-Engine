// sdl_gpu.linkage_fixtures (matall): a matrix input among others, every one read: nothing to put back, so the tool leaves it as DXC made it (v8-arch-gyo2-d3d12-pipeline review M2).
struct V { float4 p : SV_Position; float2 a : TEXCOORD0; float3x3 m : TEXCOORD1; float2 c : TEXCOORD4; };
V main(uint id : SV_VertexID) { V o; o.p = float4(id, 0, 0, 1); o.a = 1; o.m = float3x3(1, 0, 0, 0, 1, 0, 0, 0, 1); o.c = 3; return o; }
