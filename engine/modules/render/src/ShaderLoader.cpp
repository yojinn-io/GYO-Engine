// The shader loader (render-pipeline declaration 18.3 point 3, RD-17): reads the file a backend's processor writes
// (layout: plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp, ShaderFile) and checks each variant against its use's ABI.
#include "engine/render/ShaderLoader.hpp"

#include <string>
#include <utility>

#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {
namespace {

using Failure = Asset::LoaderFailure<ShaderLoaderCode>;

constexpr std::string_view kMagic = "GYOSHADR";
constexpr std::uint8_t kEncodedBit = 1;
constexpr std::uint8_t kLinearBit = 2;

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

// The ABI rule a variant breaks, or empty (ShaderAbi.hpp: the material's and the full-screen pass's fragment stage).
std::string AbiBreach(const ShaderUse use, const ShaderVariantData& variant, const bool linear) {
    const ShaderResourceCounts& r = variant.resources;
    const bool hasParameters = variant.parameterBytes > 0;
    if (r.storageTextures != 0) return "declares storage textures";
    if (use == ShaderUse::Material) {
        if (!ShaderAbi::MaterialUniformBuffersAccepted(r.uniformBuffers, hasParameters, linear)) {
            return "declares " + std::to_string(r.uniformBuffers) + " uniform buffers (a material's: its parameters', and on a linear target the linear colour's)";
        }
        if (!ShaderAbi::MaterialStorageBuffersAccepted(r.storageBuffers)) return "declares " + std::to_string(r.storageBuffers) + " storage buffers";
        if (linear && r.samplers > ShaderAbi::kMaterialLinearTexturesAtMost) {
            return "samples " + std::to_string(r.samplers) + " textures on a linear target (at most " +
                   std::to_string(ShaderAbi::kMaterialLinearTexturesAtMost) + ")";
        }
        return {};
    }
    if (r.uniformBuffers != ShaderAbi::MaterialParameterBuffers(hasParameters) || r.uniformBuffers > ShaderAbi::kFullscreenFragmentUniformBuffersAtMost) {
        return "declares " + std::to_string(r.uniformBuffers) + " uniform buffers (a full-screen pass's: its parameters' only)";
    }
    if (r.storageBuffers != 0) return "declares storage buffers";
    return {};
}

Base::Result<ShaderVariantData, Failure> ReadVariant(Reader& in, const ShaderUse use, const bool linear, const Asset::LoadContext& context) {
    const std::string name = linear ? "the linear variant" : "the encoded variant";
    ShaderVariantData variant;
    ShaderResourceCounts& r = variant.resources;
    std::uint32_t count = 0;
    if (!in.U32(r.samplers) || !in.U32(r.storageTextures) || !in.U32(r.storageBuffers) || !in.U32(r.uniformBuffers) ||
        !in.U32(variant.parameterBytes) || !in.U32(count)) {
        return Truncated(context, name + "'s counts");
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        ShaderParameter parameter;
        std::uint8_t type = 0;
        if (!in.String(parameter.name) || !in.U32(parameter.offset) || !in.U8(type)) return Truncated(context, name + "'s parameters");
        if (type < static_cast<std::uint8_t>(ShaderParameterType::Float) || type > static_cast<std::uint8_t>(ShaderParameterType::Uint4)) {
            return Fail(ShaderLoaderCode::BadValue, "a parameter's type is not one of ShaderParameterType", context, name + ": " + parameter.name);
        }
        parameter.type = static_cast<ShaderParameterType>(type);
        if (std::uint64_t{parameter.offset} + 4u * ElementsOf(parameter.type) > variant.parameterBytes) {
            return Fail(ShaderLoaderCode::BadValue, "a parameter lies past the parameters' size", context, name + ": " + parameter.name);
        }
        variant.parameters.push_back(std::move(parameter));
    }
    if (variant.parameters.empty() != (variant.parameterBytes == 0)) {
        return Fail(ShaderLoaderCode::BadValue, "the parameters' size and members disagree", context, name);
    }
    if (!in.U32(count)) return Truncated(context, name + "'s textures");
    for (std::uint32_t i = 0; i < count; ++i) {
        std::string texture;
        if (!in.String(texture)) return Truncated(context, name + "'s textures");
        variant.textures.push_back(std::move(texture));
    }
    if (variant.textures.size() != r.samplers) {
        return Fail(ShaderLoaderCode::BadValue, "the textures' names and the sampler count disagree", context, name);
    }
    if (!in.U32(count)) return Truncated(context, name + "'s code");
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
    if (const std::string breach = AbiBreach(use, variant, linear); !breach.empty()) {
        return Fail(ShaderLoaderCode::AbiMismatch, "a variant does not follow its use's ABI (ShaderAbi.hpp)", context, name + " " + breach);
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
    std::uint8_t variants = 0;
    std::uint16_t reserved = 0;
    if (!in.U32(version)) return Truncated(context, "the version");
    if (version != kVersion) return Fail(ShaderLoaderCode::UnknownVersion, "a shader file version this loader does not read", context, std::to_string(version));
    if (!in.U8(use) || !in.U8(variants) || !in.U16(reserved)) return Truncated(context, "the header");
    if (use != static_cast<std::uint8_t>(ShaderUse::Material) && use != static_cast<std::uint8_t>(ShaderUse::Fullscreen)) {
        return Fail(ShaderLoaderCode::BadValue, "the use is not one of ShaderUse", context, std::to_string(use));
    }
    if (variants == 0 || (variants & ~(kEncodedBit | kLinearBit)) != 0 || reserved != 0) {
        return Fail(ShaderLoaderCode::BadValue, "the variants are not a non-empty set of encoded and linear", context, std::to_string(variants));
    }
    ShaderData data;
    data.use = static_cast<ShaderUse>(use);
    if ((variants & kEncodedBit) != 0) {
        auto variant = ReadVariant(in, data.use, false, context);
        if (!variant) return Base::Err(std::move(variant.error()));
        data.encoded = std::move(*variant);
    }
    if ((variants & kLinearBit) != 0) {
        auto variant = ReadVariant(in, data.use, true, context);
        if (!variant) return Base::Err(std::move(variant.error()));
        data.linear = std::move(*variant);
    }
    if (!in.AtEnd()) return Fail(ShaderLoaderCode::BadValue, "bytes after the last variant", context, "the end");
    return data;
}

} // namespace GYO::Engine::Render
