// cvtt.texture, the host tool behind the image processor of the cvtt Plugin
// (docs/architecture/target/v2/cvtt.zh-Hant.md section 2): turns one "image"/"png"
// catalog entry into an "image"/"ktx2" file, or keeps it, through asset
// processing's command line contract (docs/architecture/target/v2/asset.zh-Hant.md
// section 10, version 2):
//
//   gyo_cvtt_texture_tool --process --input <file.png> --settings <file.json> --output <file>
//                         --output-settings <file.json> --dependencies <file.json> --keep <file>
//
// It exits 0 having written --output (the KTX 2.0 file, which it reads back
// with image's Ktx2Loader first) or created --keep, or prints what failed and
// exits 1. --output-settings and --dependencies are not written: a ktx2 image
// has no settings, and nothing is read besides the source.

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "TextureProcess.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"

namespace GYO::Plugins::Cvtt {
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
    std::fprintf(stderr, "gyo_cvtt_texture_tool: %s\n", message.c_str());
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

std::optional<std::vector<std::byte>> Read(Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error) {
    auto uri = Engine::IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + Engine::Base::Describe(uri.error());
        return std::nullopt;
    }
    auto bytes = Engine::IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) {
        error = path + ": " + Engine::Base::Describe(bytes.error());
        return std::nullopt;
    }
    return std::move(*bytes);
}

bool Write(Engine::IO::FS::NativeFileSystem& fs, const std::string& path, const std::vector<std::byte>& bytes, std::string& error) {
    auto uri = Engine::IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + Engine::Base::Describe(uri.error());
        return false;
    }
    if (auto written = Engine::IO::Helpers::WriteFileAtomically(fs, *uri, bytes); !written) {
        error = path + ": " + Engine::Base::Describe(written.error());
        return false;
    }
    return true;
}

int Run(int argc, char** argv) {
    std::string error;
    const std::optional<Options> options = Parse(argc, argv, error);
    if (!options) return Fail(error);
    Engine::IO::FS::NativeFileSystem fs;
    const auto png = Read(fs, options->input, error);
    if (!png) return Fail(error);
    const auto settingsBytes = Read(fs, options->settings, error);
    if (!settingsBytes) return Fail(error);
    const std::string settings(reinterpret_cast<const char*>(settingsBytes->data()), settingsBytes->size());

    auto result = ProcessTexture(*png, settings, options->input);
    if (!result) return Fail(Engine::Base::Describe(result.error()));
    if (std::holds_alternative<Kept>(*result)) {
        return Write(fs, options->keep, {}, error) ? 0 : Fail(error);
    }
    const Engine::Image::ImageData& image = std::get<Engine::Image::ImageData>(*result);
    const std::vector<std::byte> ktx2 = Engine::Image::WriteKtx2(image);
    // The tool checks its own output with the loader that reads it (image.zh-Hant.md section 3).
    Engine::Asset::LoadContext context(Engine::Asset::AssetId("cvtt.texture"), options->output, ktx2.size());
    const auto read = Engine::Image::Ktx2Loader{}.Load(ktx2, {}, context);
    if (!read || !(*read == image)) {
        return Fail("the KTX 2.0 file written does not read back as the image" +
                    (read ? std::string() : ": " + Engine::Base::Describe(read.error())));
    }
    return Write(fs, options->output, ktx2, error) ? 0 : Fail(error);
}

} // namespace
} // namespace GYO::Plugins::Cvtt

int main(int argc, char** argv) { return GYO::Plugins::Cvtt::Run(argc, argv); }
