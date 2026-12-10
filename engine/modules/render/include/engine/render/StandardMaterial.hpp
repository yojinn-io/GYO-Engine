#pragma once

// The built-in PBR material (render-pipeline declaration 19.3 point 4; Design Invariant RD-18; the user's Q3: PBR is the
// default lit material): Bevy's StandardMaterial (bevy_pbr/src/pbr_material.rs:27) as data an author fills, and the
// function that makes the Material3d it is drawn with (RD-16's mechanism, as UnlitMaterial is; Godot's BaseMaterial3D
// makes its shader and parameters the same way). An author who wants another lighting model writes a material of
// their own on the same mechanism (RP-1).
//
// Lit with the lights of Lights.hpp in Bevy's BRDF (shaders/Pbr.hlsli): Burley's diffuse, GGX's specular with Bevy's
// multiscattering, the ambient light by Bevy's EnvBRDFApprox and the ORM picture's occlusion; the camera's exposure
// multiplies the light. On a target of bytes the shader tonemaps with the camera's curve and encodes (Bevy's
// TONEMAP_IN_SHADER); on a linear one (a Hdr camera's picture) it writes linear light for the tonemapping pass.
//
// The mesh's instance colour (Mesh3d::color, bytes) multiplies baseColor, decoded to linear. A normal map needs the
// mesh's tangents (Model::GenerateTangents); a mesh without them is lit with its normals.

#include <array>
#include <memory>

#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"

namespace GYO::Engine::Render {

struct StandardMaterial final {
    // Linear RGBA, alpha straight (as Model::Material::baseColor): multiplied by baseColorTexture (decoded) and the
    // instance colour.
    std::array<float, 4> baseColor{1.0F, 1.0F, 1.0F, 1.0F};
    // A colour picture (_D), decoded to linear light.
    ImageRef baseColorTexture;
    // Linear RGB light the surface gives off, past 1 allowed; multiplied by emissiveTexture.
    std::array<float, 3> emissive{0.0F, 0.0F, 0.0F};
    // How much the camera's exposure applies to the emissive light: 0 none (the default, Bevy's), 1 all.
    float emissiveExposureWeight = 0.0F;
    // A colour picture (_E), decoded to linear light.
    ImageRef emissiveTexture;
    // 0 a mirror to 1 rough; multiplied by ormTexture's green. Bevy's default, Blender's (pbr_material.rs:881).
    float perceptualRoughness = 0.5F;
    // 0 dielectric to 1 metal; multiplied by ormTexture's blue.
    float metallic = 0.0F;
    // A dielectric's specular reflectance: F0 = 0.16 * reflectance^2 (0.5: 4%, most materials).
    float reflectance = 0.5F;
    // The _ORM picture, read as stored: red the ambient occlusion, green the roughness, blue the metallic (glTF's,
    // the user's Q4; Godot's ORMMaterial3D). Bevy has two textures for these; one picture here.
    ImageRef ormTexture;
    // The _N picture, read as stored: a tangent-space normal, OpenGL's convention (green up).
    ImageRef normalMapTexture;
    // The normal map is DirectX's (green down).
    bool flipNormalMapY = false;
    // Not lit: baseColor times baseColorTexture times the instance colour, in linear light (Bevy's unlit, glTF's
    // KHR_materials_unlit; the user's Q-B4-1). The emissive light, the lights and the exposure are not read (but the
    // camera's fog is, with fogEnabled), and as every unlit material it is not tonemapped (U1). Unlike UnlitMaterial, which multiplies the bytes as they are
    // (today's pictures), it multiplies linear light: the two differ when the colours are not white.
    bool unlit = false;
    // The camera's DistanceFog is mixed into its light (lit or unlit; Bevy's fog_enabled, pbr_material.rs:690, 946).
    bool fogEnabled = true;
    BlendMode blend = BlendMode::Opaque;
    bool depthTest = true;
    // None: written when opaque, not when blended (as Mesh3d's).
    std::optional<bool> depthWrite;
    // Back by default, as Bevy's (pbr_material.rs:944). With None both faces are drawn and lit as the front (the back
    // face's normal turned round: Bevy's double_sided).
    CullMode cull = CullMode::Back;
    TextureFilter filter = TextureFilter::Linear;
};

// The Material3d a StandardMaterial is drawn with: the shaders standard.frag and standard_linear.frag (unlit:
// standard_unlit.frag and standard_unlit_linear.frag), the textures baseColorTexture, emissiveTexture, ormTexture,
// normalMapTexture in that order (the first two Rgba8UnormSrgb, the others Rgba8Unorm; none: the white texture; unlit:
// baseColorTexture alone), the parameters ShaderAbi.hpp's StandardMaterialParameters, its blend, depth and cull.
[[nodiscard]] Material3d StandardMaterialOf(const StandardMaterial& material);

// ---- The forward decal (E declaration E.6.2 point 1; Design Invariant RD-29; Bevy's ForwardDecal,
// bevy_pbr/src/decal/forward.rs). Bevy's is a marker that swaps the entity's mesh for a quad and its material for an
// extended one; here both are values an author puts in Mesh3d and MeshMaterial3d, as materials are data. Its place, size
// and direction are its entity's GlobalTransform: the quad's normal (+Y) away from the surface it lies on, its scale
// the decal's size along x and z. Drawn without the depth test over what the camera's depth prepass saw (a camera
// without one does not draw it: counted), it colours the surface within its square and within the fade distance of it
// along its normal (ForwardDecal.hlsli).

// The decal's quad (Bevy's Rectangle::from_size(Vec2::ONE) turned to the XZ plane with generated tangents,
// forward.rs:30-38): one mesh at one node, 1 by 1 on the XZ plane centred on the origin, its normal +Y, uv (0, 0) at
// (-0.5, -0.5) and (1, 1) at (0.5, 0.5), its tangents from GenerateTangents. One shared by the whole process.
[[nodiscard]] std::shared_ptr<const Model::ModelData> ForwardDecalModel();

// The Material3d a StandardMaterial is drawn with as a forward decal (Bevy's ForwardDecalMaterialExt): StandardMaterialOf's
// with the shaders standard_decal.frag and standard_decal_linear.frag (unlit: standard_unlit_decal.frag and
// standard_unlit_decal_linear.frag), the parameters ShaderAbi.hpp's ForwardDecalParameters (its fade 1 / max(depthFadeFactor,
// 0.001): Bevy's, forward.rs:109, its default 8, :154-158), no depth test and no depth write (Bevy's depth_compare
// Always, :136). Its blend and cull are the material's (a decal is usually BlendMode::Alpha).
[[nodiscard]] Material3d ForwardDecalMaterialOf(const StandardMaterial& material, float depthFadeFactor = 8.0F);

} // namespace GYO::Engine::Render
