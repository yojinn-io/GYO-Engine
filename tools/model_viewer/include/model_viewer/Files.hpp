#pragma once

#include "model_viewer/Error.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/model/ModelData.hpp"

#include <string>

// The files a document names, read the way the game's loaders read them: a model by the model Module's FBX loader,
// a sound by the audio Module's WAV loader. Paths are UTF-8.
namespace model_viewer {

// The model with its meshes and clips; the textures are not declared (the preview draws the base colours).
// ReadFailed, or InvalidModel with the loader's cause.
[[nodiscard]] Result<GYO::Engine::Model::ModelData> LoadModel(const std::string& path);

// The model as text: its nodes as a tree, meshes, materials and clips (name, seconds, tracks).
[[nodiscard]] std::string DescribeModel(const GYO::Engine::Model::ModelData& model);

// The sound as the mixer plays it (48000 Hz PCM16, one or two channels). ReadFailed, or InvalidSound with the
// loader's cause.
[[nodiscard]] Result<GYO::Engine::Audio::Clip> LoadSound(const std::string& path);

} // namespace model_viewer
