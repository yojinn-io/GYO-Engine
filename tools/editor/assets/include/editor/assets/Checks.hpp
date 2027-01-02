#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Words.hpp"

#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What a file from outside has to be to become an asset, and the bytes it goes in as. No file is read or written here.
namespace editor::assets {

// Those of words.json here; a window puts them with the others'.
[[nodiscard]] const Words& OwnWords();
// With the foundation's.
[[nodiscard]] const Words& AllWords();

struct SoundFacts final {
    double seconds = 0;
    std::uint16_t channels = 0;
    bool isRead = false; // the game reads the source as it is too
};
struct PictureFacts final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

struct ModelFacts final {
    std::size_t paths = 0; // of a computer, which are blanked
};
// One that a model names, each once.
struct NamedPicture final {
    std::string written; // from where the model is, as its file has it
    std::string path;    // the content path that is, or that it is to be
};

struct Checked final {
    // As it goes into the game's content; empty with an error.
    std::string bytes{};
    Problems problems{};
    std::optional<SoundFacts> sound{};
    std::optional<PictureFacts> picture{};
    std::optional<ModelFacts> model{};
    // The model's, also with an error: what is wrong with them is said along with it.
    std::vector<NamedPicture> pictures{};
};

// More than this of a kind the game does not read; from kLargeBytes on GitHub warns.
[[nodiscard]] std::size_t MostBytesOf(AssetHolds holds, bool isPicture);
inline constexpr std::size_t kLargeBytes = std::size_t{50} * 1024U * 1024U;
[[nodiscard]] Problems CheckSize(std::uint64_t bytes, std::size_t most);

// A WAV as the clip the game plays: its samples as they are when it is one already. name is the source file's, for the
// noise that rounding needs: the same file always gives the same bytes.
[[nodiscard]] Checked CheckSound(std::string_view wav, std::string_view name);
// A PNG without what is not its picture: texts, the time, where and with what it was made. Its pixels stay.
[[nodiscard]] Checked CheckPicture(std::string_view png);

// An FBX as a model of that kind, in the set owner, at that content path: nothing of it is changed but the places on the
// computer it is from. Its pictures are files of their own, which are not looked at here.
[[nodiscard]] Checked CheckModel(std::string_view fbx, const AssetKind& kind, std::string_view owner, const std::string& path);
// A file of clips, by what people call it.
struct NamedClips final {
    std::string name;
    std::shared_ptr<const GYO::Engine::Model::ModelData> clips;
};
// What of the clips that move a model does not move the one that comes in its place.
[[nodiscard]] Problems CheckMoves(const GYO::Engine::Model::ModelData& before, const GYO::Engine::Model::ModelData& after, const std::vector<NamedClips>& clips);

// A name as a file of the content has it: its spaces as '_'. None when it has another character than letters and digits of
// ASCII, '_', '-' and '.', no letter or digit, or is one that Windows has no
// file of.
[[nodiscard]] std::optional<std::string> AssetName(std::string_view written);
[[nodiscard]] std::string LowerCase(std::string_view text);
// A name as that of a set: small letters, digits and '_'. None when it has others, or is one of Windows'.
[[nodiscard]] std::optional<std::string> SetName(std::string_view written);

} // namespace editor::assets
