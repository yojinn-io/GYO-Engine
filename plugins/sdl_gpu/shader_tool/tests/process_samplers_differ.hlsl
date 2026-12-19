// A game's material shader that reads a texture without a sampler (Load): the file keeps one sampler for each texture
// read, which this code does not have, so the tool refuses it.
Texture2D<float4> data : register(t0, space2);

float4 main(float4 position : SV_Position) : SV_Target0
{
    return data.Load(int3(0, 0, 0));
}
