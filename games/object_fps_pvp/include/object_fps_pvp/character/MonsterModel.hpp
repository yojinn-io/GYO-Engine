#pragma once

// The model of a monster (pvp-monster-model declaration 3, 4.1): which clip each thing a monster does plays, as its file
// (MonsterModelFile) says, and its pose at a moment. Both ends make the pose, each from what the monster's components say, and
// have the same one: nothing of a pose before is kept.

#include "object_fps_pvp/character/BodyModel.hpp"
#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/character/MonsterModelFile.hpp"
#include "object_fps_pvp/data/Refusal.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::character {

// The moves of the file, put onto its model. A clip by its place in clips.
struct MonsterModel final : BodyModel {
    struct Attack final {
        std::string name;
        std::uint32_t clip = 0;
        // The second of the clip it strikes at. nullopt: it plays from its beginning at its own speed.
        std::optional<float> strike;
    };
    struct Run final {
        std::uint32_t clip = 0;
        // As stride is the walk's.
        float stride = 0.0F;
    };
    // Its file's (MonsterModelFile::path).
    std::string path;
    float fadeSeconds = 0.0F;
    std::uint32_t stand = 0;
    std::optional<std::uint32_t> walk;
    // Only of one with a stride: over the ground its feet go faster than the walk's.
    std::optional<Run> run;
    std::optional<std::uint32_t> hurt;
    std::optional<std::uint32_t> fall;
    std::vector<Attack> attacks;
    // With a walk: the nodes of its feet (none: it has none), and how far a round of it goes (StrideMetres).
    std::vector<std::uint32_t> feet;
    std::optional<float> stride;
    // How high it reaches as it begins to stand: what is over its head hangs over that. (Not over its rest, in which a body
    // that stands bent may be far taller.)
    float standsTo = 0.0F;
};
// Reads what the file names under root. nullopt with refusal (its member the file's): a model or a clip that is not there or
// scaled; a clip whose skeleton lacks a bone of the model's or is of another size; a walk or a run that does not end where it
// began; feet that are no two bones of the model or do not tread; a run without a walk or feet, or no faster than the walk;
// two hits in a clip, or one not between its ends.
[[nodiscard]] std::optional<MonsterModel> LoadMonsterModel(const std::string& root, const MonsterModelFile& file, data::Refusal& refusal);

// How fast the ground goes by under the feet of a clip that goes so far in a round, in metres a second.
[[nodiscard]] float FeetSpeed(const MonsterModel& model, std::uint32_t clip, float stride);
// How much of a round, up to a half, the first of its feet is at its foremost in the run before or after it is in the walk: the
// two are mixed at one place of the round, where the legs are to be in the same step. 0 of one without a run.
[[nodiscard]] float RunOffWalk(const MonsterModel& model);

// A kind of monster on its model.
struct MonsterRig final {
    std::shared_ptr<const MonsterModel> model;
    // By the kind's attacks: which of the model's plays it. nullopt: none, and it strikes standing.
    std::vector<std::optional<std::size_t>> attacks;
    // hitbox.json's model_shapes, or without them its shapes: those hang on the entity, whatever the pose.
    std::vector<HitShapeDefinition> shapes;
    // Around them in every pose of the model.
    UprightCapsule enclosing;
    // What a shot is judged on (StruckBodyOf).
    struct Struck final {
        MonsterModel model;
        std::vector<HitShapeDefinition> shapes;
    } struck;
};

// The model with no more than the bones the shapes hang from and those over them, in their order, and the shapes on it: half
// a body or less to pose, and each of its bones where the whole model has it.
[[nodiscard]] MonsterRig::Struck StruckBodyOf(const MonsterModel& model, const std::vector<HitShapeDefinition>& shapes);

// One around the shapes (balls and capsules), wherever the clips it is alive in and any mix of them put the bones they hang
// from: a ray that misses it meets none of them in any pose, so that a monster nobody aims near is never posed. The dead stop
// no shot: a clip that only the fall plays is not looked at.
[[nodiscard]] UprightCapsule EnclosingCapsule(const MonsterModel& model, const std::vector<HitShapeDefinition>& shapes);

// What a monster does at a moment, as its components say it. What began after the moment has not begun.
struct PoseMoment final {
    struct Act final {
        // The place in the kind's attacks, and the step it began.
        std::size_t attack = 0;
        std::uint64_t since = 0;
        // The step it is seen in, where that is not the moment's.
        std::optional<double> step = std::nullopt;
    };
    // In the World's steps; between two of them for who sees it there.
    double step = 0.0;
    std::uint64_t stepNanoseconds = 0;
    // Which monster it is: those that stand side by side do not breathe as one.
    std::uint64_t number = 0;
    // Where in a round of its walk it is, and how much it walks: each from 0 (it stands) to 1.
    float round = 0.0F;
    float walking = 0.0F;
    // How much of its walking is running.
    float running = 0.0F;
    // Only its death ends one before it is over.
    std::optional<Act> act = std::nullopt;
    // The steps it was last hurt and died at. Who keeps it takes no hurt while the clip of the last one plays, nor while it
    // attacks: the pose would jump back to the clip's beginning.
    std::optional<std::uint64_t> hurt = std::nullopt;
    std::optional<std::uint64_t> died = std::nullopt;
};
// Kept from one pose to the next, so that posing allocates nothing after the first.
struct MonsterPoser final {
    std::vector<Model::LocalTransform> local;
    std::vector<Model::LocalTransform> layer;
    std::vector<Math::Matrix4> nodes;
};
// The pose of a kind with a model, each node in its parent's space (ModelSpace makes the matrices). From below, each over
// what is under it: it stands, walks or runs; it is hurt; it attacks, its clip's strike at the attack's own; it is dead, and falls
// from where it was at its death. Each begins and, but for the fall, ends mixed with what is under it for fade_seconds, or for
// half of what it has when that is shorter: a strike is always the attack's own pose.
const std::vector<Model::LocalTransform>& PoseMonster(const CharacterDefinition& kind, const PoseMoment& moment, MonsterPoser& poser);
// The shapes of a kind with a model in that pose, in their order, of one standing at feet and facing yaw.
[[nodiscard]] std::vector<HitShape> PlaceStruck(const CharacterDefinition& kind, const PoseMoment& moment, const Math::Vec3& feet, float yaw,
                                                MonsterPoser& poser);
// ... of one that lies where it fell, its fall over. Empty: no fall of its model, or no bone that its shapes hang from, says
// how it lies.
[[nodiscard]] std::vector<HitShape> PlaceFallen(const CharacterDefinition& kind);

} // namespace object_fps_pvp::character
