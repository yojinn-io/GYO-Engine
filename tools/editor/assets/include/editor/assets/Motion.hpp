#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Error.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A clip as it moves a model, and what happens at its moments: the markers and the sounds of the set it is in.
namespace editor::assets {

using Pose = std::vector<GYO::Engine::Math::Matrix4>; // of each node, in the model's space

// A file of clips, read as the game reads one. An error is InvalidFormat, also for one without a clip.
[[nodiscard]] Result<std::shared_ptr<const GYO::Engine::Model::ModelData>> ReadClips(std::string_view bytes);
// Which bytes a file has, as far as its size and its time tell; none when it is not there.
struct FileStamp final {
    std::uint64_t size = 0;
    std::chrono::nanoseconds modified{};
    [[nodiscard]] friend bool operator==(const FileStamp&, const FileStamp&) = default;
};
[[nodiscard]] std::optional<FileStamp> StampOf(const std::string& file);
// What is in files, by their paths. One is read again only when it has changed: reading one takes a frame or two.
template <class T>
class Remembered final {
public:
    // read(): std::optional<T>; none for a file that is not there or cannot be read.
    template <class Read>
    [[nodiscard]] const std::optional<T>& Of(const std::string& file, const Read& read) {
        const auto stamp = StampOf(file);
        const auto known = known_.find(file);
        if (stamp && known != known_.end() && known->second.stamp == stamp) return known->second.value;
        return known_.insert_or_assign(file, Known{stamp, read()}).first->second.value;
    }

private:
    struct Known final {
        std::optional<FileStamp> stamp;
        std::optional<T> value;
    };
    std::map<std::string, Known> known_;
};
// How long each clip of a file takes, by its name.
class ClipLengths final {
public:
    using Lengths = std::map<std::string, double, std::less<>>;
    // None for a file that is not there or cannot be read.
    [[nodiscard]] const std::optional<Lengths>& Of(const std::string& file);

private:
    Remembered<Lengths> known_;
};
// The clip on a model, node by node of the same name; none when the clip's file has not every joint of the model, or
// nothing of it, as the game has it. One moved alone keeps its own proportions. Those moved together are where the clip's
// file has them, or a gun would not be in its hands.
[[nodiscard]] std::optional<GYO::Engine::Model::AnimationClip> ClipOn(const GYO::Engine::Model::ModelData& source, const GYO::Engine::Model::AnimationClip& clip,
                                                                      const GYO::Engine::Model::ModelData& target, bool isTogether = false);
// No clip: as the model is at rest.
[[nodiscard]] Pose PoseOf(const GYO::Engine::Model::ModelData& model, const GYO::Engine::Model::AnimationClip* clip, double seconds, GYO::Engine::Model::Wrap wrap);
// Of what is seen in that pose; where the nodes are when nothing is.
[[nodiscard]] GYO::Engine::Math::Aabb BoundsOf(const GYO::Engine::Model::ModelData& model, const Pose& pose);

// ---- what happens at its moments

// The files of a set that say it, as SoundingFiles has them; none: it is not there.
struct SoundingTexts final {
    std::optional<std::string> markers;
    std::optional<std::string> sounds;
    std::string from;

    [[nodiscard]] friend bool operator==(const SoundingTexts&, const SoundingTexts&) = default;
};

struct SoundAt final {
    std::string id;
    double sync = 0; // seconds into the sound that are heard at the moment
    double gain = 1;
    std::string group;
    bool operator==(const SoundAt&) const = default;
};

// Which moment it is, whatever is done to it or put beside it. Files give them no name of their own: once one is taken out,
// another may be at its place.
struct Which final {
    std::string place;
    std::string event;
    bool operator==(const Which&) const = default;
};

struct Moment final {
    [[nodiscard]] Which Is() const { return {place, event}; }

    std::string event;
    double seconds = 0; // of the clip; of one that is of no clip 0
    // Its place in the markers' file; empty: it is of no clip.
    std::string place{};
    // What the game's description says of it; none: only the file has the name, as one that was given to a sound.
    const AssetEvent* known = nullptr;
    std::optional<SoundAt> sound{};
};

// Of a clip, in the order they come, and before them those of no clip that a game's file has this one for: named has the
// members that name it. A file that is not as it should be has none.
[[nodiscard]] std::vector<Moment> MomentsOf(const AssetKind& kind, const SoundingTexts& texts, std::string_view model, std::string_view clip,
                                            const std::vector<std::string>& named);
// The file of the clip that a member of the markers' file is in; empty: of none.
[[nodiscard]] std::string ClipAt(const SoundingTexts& texts, std::string_view member);

} // namespace editor::assets
