// The shader loader (render-pipeline declaration 18.3 point 3, RD-19): reads render's shader file (its layout is in
// ShaderData.hpp; a backend's processor writes it) and checks each variant against its use's ABI.
#include "engine/render/ShaderLoader.hpp"

#include <string>
#include <utility>

#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {
namespace {

using Failure = Asset::LoaderFailure<ShaderLoaderCode>;

constexpr std::string_view kMagic = "GYOSHADR";

// Reads the file's parts in order; the first part that does not fit stops it (Truncated).
class Reader final {
public:
    explicit Reader(const std::span<const std::byte> bytes) : bytes_(bytes) {}

    [[nodiscard]] bool U8(std::uint8_t& value) {
        if (!Has(1)) return false;
        value = std::to_integer<std::uint8_t>(bytes_[at_++]);
        return true;
    }
    [[nodiscard]] bool U16(std::uint16_t& value) {
        if (!Has(2)) return false;
        value = static_cast<std::uint16_t>(std::to_integer<std::uint16_t>(bytes_[at_]) | (std::to_integer<std::uint16_t>(bytes_[at_ + 1]) << 8));
        at_ += 2;
        return true;
    }
    [[nodiscard]] bool U32(std::uint32_t& value) {
        if (!Has(4)) return false;
        value = 0;
        for (std::size_t i = 0; i < 4; ++i) value |= std::to_integer<std::uint32_t>(bytes_[at_ + i]) << (8 * i);
        at_ += 4;
        return true;
    }
    [[nodiscard]] bool String(std::string& text) {
        std::uint32_t size = 0;
        if (!U32(size) || !Has(size)) return false;
        text.assign(reinterpret_cast<const char*>(bytes_.data() + at_), size);
        at_ += size;
        return true;
    }
    [[nodiscard]] bool Raw(std::vector<std::uint8_t>& data) {
        std::uint32_t size = 0;
        if (!U32(size) || !Has(size)) return false;
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes_.data() + at_);
        data.assign(first, first + size);
        at_ += size;
        return true;
    }
    [[nodiscard]] bool AtEnd() const noexcept { return at_ == bytes_.size(); }

private:
    [[nodiscard]] bool Has(const std::size_t size) const noexcept { return bytes_.size() - at_ >= size; }

    std::span<const std::byte> bytes_;
    std::size_t at_ = 0;
};

Base::Err<Failure> Fail(const ShaderLoaderCode code, const char* message, const Asset::LoadContext& context, const std::string& detail) {
    return Base::Err(Failure::Make(code, message, context.Id().Text() + " (" + context.Path() + "): " + detail));
}

Base::Err<Failure> Truncated(const Asset::LoadContext& context, const std::string& part) {
    return Fail(ShaderLoaderCode::Truncated, "the shader file ends inside a part", context, part);
}

// The ABI rule a variant breaks, or nullptr (ShaderAbi.hpp's MaterialMisfit, MaterialVertexMisfit and FullscreenMisfit,
// the rules a backend checks each draw by): a material's textures and a full-screen pass's inputs are the shader's
// samplers (and the view's textures it reads, ResourcesOf), its parameters the cbuffer's lanes; a full-screen shader
// has its main fragment stage alone.
const char* AbiBreach(const ShaderUse use, const ShaderLayout& layout, const ShaderVariantKey key, const ShaderVariantData& variant) {
    const std::size_t parameterBytes = ShaderAbi::ParameterLanes(layout.parameterBytes);
    const ShaderResourceCounts resources = ResourcesOf(layout, key.stage, variant);
    if (use == ShaderUse::Fullscreen) {
        if (key != FragmentKey(key.colourSpace)) return "a full-screen shader has its main fragment stage alone";
        return ShaderAbi::FullscreenMisfit(resources, layout.textures.size(), parameterBytes);
    }
    if (key.stage == ShaderStage::Vertex) return ShaderAbi::MaterialVertexMisfit(resources, parameterBytes);
    return ShaderAbi::MaterialMisfit(resources, layout.textures.size(), parameterBytes, key.colourSpace == ColourSpace::Linear);
}

// A variant's key: each field one of its axis's values (ShaderData.hpp), and Encoded where the colour space is not
// the variant's (a stage other than Fragment, a pass other than Main).
Base::Result<ShaderVariantKey, Failure> ReadKey(Reader& in, const Asset::LoadContext& context) {
    std::uint8_t stage = 0;
    std::uint8_t pass = 0;
    std::uint8_t space = 0;
    std::uint8_t dither = 0;
    if (!in.U8(stage) || !in.U8(pass) || !in.U8(space) || !in.U8(dither)) return Truncated(context, "a variant's key");
    const auto bad = [&context](const char* what) { return Fail(ShaderLoaderCode::BadValue, what, context, "a variant's key"); };
    if (stage != static_cast<std::uint8_t>(ShaderStage::Vertex) && stage != static_cast<std::uint8_t>(ShaderStage::Fragment)) {
        return bad("the stage is not one of ShaderStage");
    }
    if (pass != static_cast<std::uint8_t>(ShaderPass::Main) && pass != static_cast<std::uint8_t>(ShaderPass::Prepass)) {
        return bad("the pass is not one of ShaderPass");
    }
    if (space != static_cast<std::uint8_t>(ColourSpace::Encoded) && space != static_cast<std::uint8_t>(ColourSpace::Linear)) {
        return bad("the colour space is not one of ColourSpace");
    }
    // Dither is F2's to turn on: this Engine reads no dithered variant.
    if (dither != 0) return bad("the dither is not one this Engine reads");
    const ShaderVariantKey key{static_cast<ShaderStage>(stage), static_cast<ShaderPass>(pass), static_cast<ColourSpace>(space), false};
    if (key.stage != ShaderStage::Fragment && key.colourSpace != ColourSpace::Encoded) return bad("a colour space on a variant that has none");
    // The prepass's fragment stage is the Engine's (ShaderPass; RC-C4-2): a material's prepass variant is a vertex stage.
    if (key.pass == ShaderPass::Prepass && key.stage != ShaderStage::Vertex) return bad("a prepass variant of a stage other than Vertex");
    return key;
}

// The shader's parameters and textures, every variant's.
Base::Result<ShaderLayout, Failure> ReadLayout(Reader& in, const Asset::LoadContext& context) {
    ShaderLayout layout;
    std::uint32_t count = 0;
    if (!in.U32(layout.parameterBytes) || !in.U32(count)) return Truncated(context, "the parameters");
    for (std::uint32_t i = 0; i < count; ++i) {
        ShaderParameter parameter;
        std::uint8_t type = 0;
        if (!in.String(parameter.name) || !in.U32(parameter.offset) || !in.U8(type)) return Truncated(context, "the parameters");
        if (type < static_cast<std::uint8_t>(ShaderParameterType::Float) || type > static_cast<std::uint8_t>(ShaderParameterType::Uint4)) {
            return Fail(ShaderLoaderCode::BadValue, "a parameter's type is not one of ShaderParameterType", context, parameter.name);
        }
        parameter.type = static_cast<ShaderParameterType>(type);
        if (std::uint64_t{parameter.offset} + 4u * ElementsOf(parameter.type) > layout.parameterBytes) {
            return Fail(ShaderLoaderCode::BadValue, "a parameter lies past the parameters' size", context, parameter.name);
        }
        layout.parameters.push_back(std::move(parameter));
    }
    if (layout.parameters.empty() != (layout.parameterBytes == 0)) {
        return Fail(ShaderLoaderCode::BadValue, "the parameters' size and members disagree", context, "the parameters");
    }
    if (!in.U32(count)) return Truncated(context, "the textures");
    for (std::uint32_t i = 0; i < count; ++i) {
        std::string texture;
        if (!in.String(texture)) return Truncated(context, "the textures");
        layout.textures.push_back(std::move(texture));
    }
    if (!in.U32(layout.viewTextures)) return Truncated(context, "the view textures");
    return layout;
}

Base::Result<ShaderVariantData, Failure> ReadVariant(Reader& in, const ShaderUse use, const ShaderLayout& layout, const ShaderVariantKey key,
                                                     const Asset::LoadContext& context) {
    const std::string name = std::string("the variant ") + (key.stage == ShaderStage::Vertex ? "vertex" : "fragment") +
                             (key.stage == ShaderStage::Fragment ? (key.colourSpace == ColourSpace::Linear ? " linear" : " encoded") : "");
    ShaderVariantData variant;
    std::uint32_t count = 0;
    if (!in.U32(variant.storageTextures) || !in.U32(variant.storageBuffers) || !in.U32(variant.uniformBuffers) || !in.U32(count)) {
        return Truncated(context, name + "'s counts");
    }
    if (count == 0) return Fail(ShaderLoaderCode::BadValue, "a variant has no code", context, name);
    for (std::uint32_t i = 0; i < count; ++i) {
        ShaderCode code;
        std::uint8_t format = 0;
        if (!in.U8(format) || !in.String(code.entryPoint) || !in.Raw(code.bytes)) return Truncated(context, name + "'s code");
        if (format < static_cast<std::uint8_t>(ShaderCodeFormat::Spirv) || format > static_cast<std::uint8_t>(ShaderCodeFormat::Metallib)) {
            return Fail(ShaderLoaderCode::BadValue, "a code's format is not one of ShaderCodeFormat", context, name);
        }
        code.format = static_cast<ShaderCodeFormat>(format);
        variant.code.push_back(std::move(code));
    }
    if (const char* breach = AbiBreach(use, layout, key, variant); breach != nullptr) {
        return Fail(ShaderLoaderCode::AbiMismatch, "a variant does not follow its use's ABI (ShaderAbi.hpp)", context, name + ": " + breach);
    }
    return variant;
}

} // namespace

Base::Result<ShaderLoaderSettings, Asset::LoaderFailure<ShaderLoaderCode>> ShaderLoader::ParseSettings(
    const std::optional<std::string_view> settingsJson) const {
    if (settingsJson && *settingsJson != "{}") {
        return Base::Err(Failure::Make(ShaderLoaderCode::BadSettings, "a shader file has no settings (the processing settings stay with the source entry)",
                                       std::string(*settingsJson)));
    }
    return ShaderLoaderSettings{};
}

Base::Result<ShaderData, Asset::LoaderFailure<ShaderLoaderCode>> ShaderLoader::Load(const std::span<const std::byte> bytes,
                                                                                  const ShaderLoaderSettings& /*settings*/,
                                                                                  Asset::LoadContext& context) const {
    Reader in(bytes);
    for (const char expected : kMagic) {
        std::uint8_t c = 0;
        if (!in.U8(c) || c != static_cast<std::uint8_t>(expected)) {
            return Fail(ShaderLoaderCode::NotShader, "not a shader file (no GYOSHADR magic)", context, "the first 8 bytes");
        }
    }
    std::uint32_t version = 0;
    std::uint8_t use = 0;
    std::uint8_t reserved = 0;
    std::uint16_t count = 0;
    if (!in.U32(version)) return Truncated(context, "the version");
    if (version != kVersion) return Fail(ShaderLoaderCode::UnknownVersion, "a shader file version this loader does not read", context, std::to_string(version));
    if (!in.U8(use) || !in.U8(reserved) || !in.U16(count)) return Truncated(context, "the header");
    if (use != static_cast<std::uint8_t>(ShaderUse::Material) && use != static_cast<std::uint8_t>(ShaderUse::Fullscreen)) {
        return Fail(ShaderLoaderCode::BadValue, "the use is not one of ShaderUse", context, std::to_string(use));
    }
    if (count == 0 || reserved != 0) return Fail(ShaderLoaderCode::BadValue, "the header has no variant, or its reserved byte is not 0", context, std::to_string(count));
    ShaderData data;
    data.use = static_cast<ShaderUse>(use);
    auto layout = ReadLayout(in, context);
    if (!layout) return Base::Err(std::move(layout.error()));
    data.layout = std::move(*layout);
    for (std::uint16_t i = 0; i < count; ++i) {
        auto key = ReadKey(in, context);
        if (!key) return Base::Err(std::move(key.error()));
        if (!data.variants.empty() && !(data.variants.back().key < *key)) {
            return Fail(ShaderLoaderCode::BadValue, "the variants are not in ascending key order, or a key is there twice", context, "a variant's key");
        }
        auto variant = ReadVariant(in, data.use, data.layout, *key, context);
        if (!variant) return Base::Err(std::move(variant.error()));
        data.variants.push_back(ShaderVariantEntry{*key, std::move(*variant)});
    }
    if (!in.AtEnd()) return Fail(ShaderLoaderCode::BadValue, "bytes after the last variant", context, "the end");
    return data;
}

} // namespace GYO::Engine::Render
