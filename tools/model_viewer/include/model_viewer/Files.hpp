#pragma once

#include "model_viewer/Error.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/model/ModelData.hpp"

#include <cstdint>
#include <string>
#include <string_view>

// The files a document names, read the way the game's loaders read them: a model by the model Module's FBX loader,
// a sound by the audio Module's WAV loader. Paths are UTF-8.
namespace model_viewer {

// The end of each kind of file's name, compared in any case.
inline constexpr std::string_view kDocumentSuffix = ".model_events.json";
inline constexpr std::string_view kModelSuffix = ".fbx";
inline constexpr std::string_view kSoundSuffix = ".wav";

// What a path given to the viewer is, by the end of its name (kDocumentSuffix, kModelSuffix).
enum class PathKind : std::uint8_t {
    Unknown,
    Document,
    Model,
};
[[nodiscard]] PathKind ClassifyPath(std::string_view path);
// Whether the path's name ends in suffix, in any case.
[[nodiscard]] bool EndsWith(std::string_view path, std::string_view suffix) noexcept;

// The model with its meshes and clips; the textures are not declared (the preview draws the base colours).
// ReadFailed, or InvalidModel with the loader's cause.
[[nodiscard]] Result<GYO::Engine::Model::ModelData> LoadModel(const std::string& path);

// The model as text: its nodes as a tree, meshes, materials and clips (name, seconds, tracks).
[[nodiscard]] std::string DescribeModel(const GYO::Engine::Model::ModelData& model);

// The sound as the mixer plays it (48000 Hz PCM16, one or two channels). ReadFailed, or InvalidSound with the
// loader's cause.
[[nodiscard]] Result<GYO::Engine::Audio::Clip> LoadSound(const std::string& path);

} // namespace model_viewer
