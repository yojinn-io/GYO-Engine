// render.ibl, the host tool behind render's environment-light processor (IblBake.hpp; C declaration 4.3 point 6):
// turns one "image"/"ibl" catalog entry (a recipe) into an "image"/"ktx2" cube through asset processing's command line
// contract (docs/architecture/target/v2/asset.zh-Hant.md section 10, version 2):
//
//   gyo_ibl_tool --process --input <recipe.ibl> --settings <file.json> --output <file> --output-settings <file.json>
//                --dependencies <file.json> --keep <file>
//
// It exits 0 having written --output (the KTX 2.0 file, read back with image's Ktx2Loader first) and --dependencies
// (the sky the recipe names, read besides it), or prints what failed and exits 1. A recipe is always processed: --keep
// is not made; the entry's settings are not read (the recipe is the source) and --output-settings is not written.

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "IblBake.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/json/Writer.hpp"
#include "engine/os/Files.hpp"

namespace GYO::Engine::Render::Ibl {
namespace {

struct Options final {
    bool process = false;
    std::string input;
    std::string settings;
    std::string output;
    std::string outputSettings;
    std::string dependencies;
    std::string keep;
};

int Fail(const std::string& message) {
    std::fprintf(stderr, "gyo_ibl_tool: %s\n", message.c_str());
    return 1;
}

std::optional<Options> Parse(const int argc, char** argv, std::string& error) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--process") {
            options.process = true;
            continue;
        }
        std::string* target = argument == "--input"             ? &options.input
                              : argument == "--settings"        ? &options.settings
                              : argument == "--output"          ? &options.output
                              : argument == "--output-settings" ? &options.outputSettings
                              : argument == "--dependencies"    ? &options.dependencies
                              : argument == "--keep"            ? &options.keep
                                                                : nullptr;
        if (target == nullptr) {
            error = "unknown argument " + std::string(argument);
            return std::nullopt;
        }
        if (i + 1 >= argc) {
            error = "missing value after " + std::string(argument);
            return std::nullopt;
        }
        *target = argv[++i];
    }
    if (!options.process || options.input.empty() || options.settings.empty() || options.output.empty() ||
        options.outputSettings.empty() || options.dependencies.empty() || options.keep.empty()) {
        error = "--process needs --input, --settings, --output, --output-settings, --dependencies and --keep";
        return std::nullopt;
    }
    return options;
}

std::optional<std::vector<std::byte>> Read(IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error) {
    auto uri = IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + Base::Describe(uri.error());
        return std::nullopt;
    }
    auto bytes = IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) {
        error = path + ": " + Base::Describe(bytes.error());
        return std::nullopt;
    }
    return std::move(*bytes);
}

bool Write(IO::FS::NativeFileSystem& fs, const std::string& path, const std::vector<std::byte>& bytes, std::string& error) {
    auto uri = IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + Base::Describe(uri.error());
        return false;
    }
    if (auto written = IO::Helpers::WriteFileAtomically(fs, *uri, bytes); !written) {
        error = path + ": " + Base::Describe(written.error());
        return false;
    }
    return true;
}

int Run(int argc, char** argv) {
    std::string error;
    const std::optional<Options> options = Parse(argc, argv, error);
    if (!options) return Fail(error);
    IO::FS::NativeFileSystem fs;
    const auto recipeBytes = Read(fs, options->input, error);
    if (!recipeBytes) return Fail(error);
    const auto recipe = ParseRecipe(std::string_view(reinterpret_cast<const char*>(recipeBytes->data()), recipeBytes->size()));
    if (!recipe) return Fail(options->input + ": " + Base::Describe(recipe.error()));
    // The sky, beside the recipe; absolute, as --dependencies lists it (resolved by the OS layer).
    const std::string beside = (std::filesystem::path(options->input).parent_path() / recipe->source).lexically_normal().generic_string();
    const auto absolute = OS::Files::MakeAbsolute(beside);
    if (!absolute) return Fail(beside + ": " + Base::Describe(absolute.error()));
    const std::string& sky = *absolute;
    const auto skyBytes = Read(fs, sky, error);
    if (!skyBytes) return Fail(error);
    auto image = Bake(*recipe, *skyBytes, sky);
    if (!image) return Fail(Base::Describe(image.error()));
    const std::vector<std::byte> ktx2 = Image::WriteKtx2(*image);
    // The tool checks its own output with the loader that reads it (image.zh-Hant.md section 3).
    Asset::LoadContext context(Asset::AssetId("render.ibl"), options->output, ktx2.size());
    const auto read = Image::Ktx2Loader{}.Load(ktx2, {}, context);
    if (!read || !(*read == *image)) {
        return Fail("the KTX 2.0 file written does not read back as the image" + (read ? std::string() : ": " + Base::Describe(read.error())));
    }
    std::string dependencies;
    Json::Writer writer(dependencies);
    writer.BeginObject();
    writer.Key("version");
    writer.Int(1);
    writer.Key("files");
    writer.BeginArray();
    writer.String(sky);
    writer.EndArray();
    writer.EndObject();
    if (auto done = writer.Finish(); !done) return Fail("the dependencies' JSON: " + done.error().message);
    const auto* text = reinterpret_cast<const std::byte*>(dependencies.data());
    if (!Write(fs, options->dependencies, std::vector<std::byte>(text, text + dependencies.size()), error)) return Fail(error);
    return Write(fs, options->output, ktx2, error) ? 0 : Fail(error);
}

} // namespace
} // namespace GYO::Engine::Render::Ibl

int main(int argc, char** argv) { return GYO::Engine::Render::Ibl::Run(argc, argv); }
