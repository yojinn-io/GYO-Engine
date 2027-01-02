#include "object_fps_pvp/character/MonsterModel.hpp"

#include "character/ModelFiles.hpp"
#include "data/AnimEvents.hpp"
#include "data/FieldTable.hpp"
#include "object_fps_pvp/character/Stride.hpp"

#include "engine/base/Assert.hpp"
#include "engine/model/Animation.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::character {

namespace {

// read, its error behind the member of the file it is of; what refuses a member further in already does.
template <typename Read>
auto Of(const std::string& member, Read&& read) {
    try {
        return read();
    } catch (const data::FieldRefused&) {
        throw;
    } catch (const std::runtime_error& failure) {
        throw data::FieldRefused(member, member + ": " + failure.what());
    }
}

// Where a node of the body is in the clip, at each of so many moments of a round and at its end.
std::vector<Math::Vec3> PathOf(const Model::ModelData& body, const Model::AnimationClip& clip, const std::uint32_t node, const std::size_t moments) {
    std::vector<Model::LocalTransform> local(body.nodes.size());
    std::vector<Math::Matrix4> posed(body.nodes.size());
    std::vector<Math::Vec3> path;
    for (std::size_t moment = 0; moment <= moments; ++moment) {
        const float seconds = clip.duration * static_cast<float>(moment) / static_cast<float>(moments);
        Model::SampleClip(body.nodes, clip, seconds, Model::Wrap::Clamp, local);
        Model::ComputeModelSpace(body.nodes, local, posed);
        path.push_back(Math::TransformPoint(posed[node], {}));
    }
    return path;
}

// How far over the ground the clip's end has its uppermost bone from where its beginning has it.
float Travel(const Model::ModelData& body, const Model::AnimationClip& clip) {
    const std::vector<bool> bones = BonesOf(body);
    const auto top = std::ranges::find(bones, true) - bones.begin();
    const std::vector<Math::Vec3> path = PathOf(body, clip, static_cast<std::uint32_t>(top), 1);
    return std::hypot(path.back().x - path.front().x, path.back().z - path.front().z);
}

// The clip of the file's member stays in its place.
void CheckInPlace(const Model::ModelData& body, const Model::AnimationClip& clip, const std::string& member) {
    constexpr float kInPlace = 0.01F;
    if (const float travel = Travel(body, clip); travel > kInPlace) {
        throw data::FieldRefused(member, member + ": the clip '" + clip.name + "' ends " + Written(travel) + " m from where it began: export it in its place");
    }
}
// StrideMetres, or what refuses the member.
float StrideOf(const Model::ModelData& body, const Model::AnimationClip& clip, const std::vector<std::uint32_t>& feet, const std::string& member) {
    std::string error;
    const std::optional<float> stride = StrideMetres(body.nodes, clip, feet, error);
    if (!stride) throw data::FieldRefused(member, member + ": " + error);
    return *stride;
}

std::vector<std::uint32_t> ReadFeet(const std::vector<std::string>& names, const Model::ModelData& body) {
    std::vector<std::uint32_t> feet;
    for (const std::string& name : names) {
        const auto node = body.FindNode(name);
        if (!node) throw std::runtime_error("the model has no node '" + name + "'");
        if (std::ranges::find(feet, *node) != feet.end()) throw std::runtime_error("both are '" + name + "'");
        feet.push_back(*node);
    }
    return feet;
}

// The second of the clip an attack strikes at. events: the file's id, marks its text.
std::optional<float> ReadStrike(const std::string& events, const std::string& marks, const MonsterModelFile::Attack& attack, const float duration) {
    const std::vector<float> hits = Of("events", [&] { return data::EventSeconds(marks, events, attack.model, attack.clip, "hit"); });
    if (hits.empty()) return std::nullopt;
    if (hits.size() > 1) throw std::runtime_error("the clip '" + attack.clip + "' has more than one hit in " + events);
    if (!(hits.front() > 0.0F && hits.front() < duration)) {
        throw std::runtime_error("the hit at " + Written(hits.front()) + " s is not between the ends of the clip '" + attack.clip + "' (" + Written(duration) + " s)");
    }
    return hits.front();
}

// A node of a model over all of the clips it is alive in and its rest: every place it is at in its parent's space, and whether it ever
// leaves its rest.
struct NodeMotion final {
    std::vector<Math::Vec3> places;
    bool still = true;

    // The farthest from its parent.
    [[nodiscard]] float Length() const {
        float longest = 0.0F;
        for (const Math::Vec3& place : places) longest = std::max(longest, Math::Length(place));
        return longest;
    }
};
std::vector<NodeMotion> MotionsOf(const MonsterModel& model) {
    std::vector<bool> alive(model.clips.size(), false);
    alive[model.stand] = true;
    if (model.walk) alive[*model.walk] = true;
    if (model.run) alive[model.run->clip] = true;
    if (model.hurt) alive[*model.hurt] = true;
    for (const MonsterModel::Attack& attack : model.attacks) alive[attack.clip] = true;

    // What an exporter rounds off, a node that nothing moves having keys too: a tenth of a millimetre, and an angle that
    // moves what is three metres away by as little.
    constexpr float kSamePlace = 1e-4F;
    constexpr float kSameTurn = 2e-5F;
    const std::vector<Model::Node>& nodes = model.body->nodes;
    std::vector<NodeMotion> motions(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i) motions[i].places.push_back(nodes[i].rest.translation);
    for (std::size_t i = 0; i < model.clips.size(); ++i) {
        if (!alive[i]) continue;
        for (const Model::Track& track : model.clips[i].tracks) {
            const Model::LocalTransform& rest = nodes[track.node].rest;
            NodeMotion& motion = motions[track.node];
            for (const Math::Vec3& place : track.translation.values) {
                motion.places.push_back(place);
                if (Math::Length(place - rest.translation) > kSamePlace) motion.still = false;
            }
            const Math::Quaternion back{-rest.rotation.x, -rest.rotation.y, -rest.rotation.z, rest.rotation.w};
            for (const Math::Quaternion& turn : track.rotation.values) {
                const Math::Quaternion by = Math::Multiply(back, turn);
                if (Math::Length(Math::Vec3{by.x, by.y, by.z}) > kSameTurn) motion.still = false;
            }
        }
    }
    return motions;
}

// How much of whole part is, from 0 to 1; 1 of nothing.
float Share(const double part, const double whole) { return whole > 0.0 ? static_cast<float>(std::clamp(part / whole, 0.0, 1.0)) : 1.0F; }

} // namespace

std::optional<MonsterModel> LoadMonsterModel(const std::string& root, const MonsterModelFile& file, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        ModelFiles files(root);
        MonsterModel model;
        model.path = file.path;
        model.fadeSeconds = file.fadeSeconds;
        model.bodyAssetId = file.model;
        const auto body = Of("model", [&] {
            auto read = std::make_shared<const Model::ModelData>(files.Fbx(file.model));
            if (std::ranges::none_of(BonesOf(*read), std::identity{})) throw std::runtime_error("no bone moves a vertex of it");
            return read;
        });
        model.body = body;
        ClipPool pool(files, *body, model.clips, ClipPool::Size::Same);
        const auto put = [&pool](const std::string& member, const std::optional<sim::ClipRef>& clip) {
            return clip ? std::optional(Of(member, [&] { return pool.Index(*clip); })) : std::nullopt;
        };
        model.stand = *put("stand", file.stand);
        {
            std::vector<Model::LocalTransform> local(body->nodes.size());
            std::vector<Math::Matrix4> nodes;
            Model::SampleClip(body->nodes, model.clips[model.stand], 0.0F, Model::Wrap::Clamp, local);
            ModelSpace(model, local, nodes);
            model.standsTo = UprightOf(*body, nodes).highest;
        }
        model.walk = put("walk", file.walk);
        model.hurt = put("hurt", file.hurt);
        model.fall = put("fall", file.fall);
        if (model.walk) {
            CheckInPlace(*body, model.clips[*model.walk], "walk");
            if (file.feet) {
                model.feet = Of("feet", [&] { return ReadFeet(*file.feet, *body); });
                model.stride = StrideOf(*body, model.clips[*model.walk], model.feet, "walk");
            }
        }
        if (const auto run = put("run", file.run)) {
            if (!model.stride) throw data::FieldRefused("run", "run: without a walk and its feet nothing says when it runs");
            CheckInPlace(*body, model.clips[*run], "run");
            model.run = {*run, StrideOf(*body, model.clips[*run], model.feet, "run")};
            const float walks = FeetSpeed(model, *model.walk, *model.stride), runs = FeetSpeed(model, *run, model.run->stride);
            if (!(runs > walks)) {
                throw data::FieldRefused("run", "run: its feet go " + Written(runs) + " m/s, no faster than the walk's " + Written(walks));
            }
        }
        const std::string marks = file.events ? Of("events", [&] {
            std::string text = files.Text(*file.events);
            // Read once for its own sake: one that is wrong is refused though no attack asks for a clip of it.
            static_cast<void>(data::EventSeconds(text, *file.events, {}, {}, {}));
            return text;
        }) : std::string();
        const std::vector<MonsterModelFile::Attack> attacks = file.attacks.value_or(std::vector<MonsterModelFile::Attack>{});
        for (std::size_t i = 0; i < attacks.size(); ++i) {
            const MonsterModelFile::Attack& attack = attacks[i];
            Of("attacks[" + std::to_string(i) + "]", [&] {
                const std::uint32_t clip = pool.Index({attack.model, attack.clip});
                const auto strike = file.events ? ReadStrike(*file.events, marks, attack, model.clips[clip].duration) : std::nullopt;
                model.attacks.push_back({attack.attack, clip, strike});
            });
        }
        return model;
    });
}

float FeetSpeed(const MonsterModel& model, const std::uint32_t clip, const float stride) { return stride / model.clips[clip].duration; }

float RunOffWalk(const MonsterModel& model) {
    if (!model.run) return 0.0F;
    constexpr std::size_t kMoments = 192;
    const auto foremost = [&model](const std::uint32_t clip) {
        const std::vector<Math::Vec3> path = PathOf(*model.body, model.clips[clip], model.feet.front(), kMoments);
        return static_cast<float>(std::ranges::max_element(path, {}, &Math::Vec3::z) - path.begin()) / static_cast<float>(kMoments);
    };
    const float apart = std::abs(foremost(model.run->clip) - foremost(*model.walk));
    return std::min(apart, 1.0F - apart);
}

UprightCapsule EnclosingCapsule(const MonsterModel& model, const std::vector<HitShapeDefinition>& shapes) {
    constexpr float kSlack = 0.02F;
    GYO_ASSERT(!shapes.empty() && "a kind has a shape of each of its parts, one at least");
    const std::vector<Model::Node>& nodes = model.body->nodes;
    const std::vector<NodeMotion> motions = MotionsOf(model);
    const std::vector<Math::Matrix4> rest = RestNodes(*model.body);
    UprightCapsule around{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest(), 0.0F};
    // A ball about a place.
    const auto hold = [&around](const Math::Vec3& middle, const float radius) {
        around.bottom = std::min(around.bottom, middle.y);
        around.top = std::max(around.top, middle.y);
        around.radius = std::max(around.radius, std::hypot(middle.x, middle.z) + radius);
    };
    // Whatever turns the bones on the way to a point, it is no farther from the uppermost that moves than they are long
    // together. A mix of poses is no exception: it turns each bone, and has it between the places the poses have it at.
    const auto holdOnBone = [&](const std::uint32_t node, const Math::Vec3& offset, const float radius) {
        std::uint32_t uppermost = Model::kNoParent;
        for (std::uint32_t above = node; above != Model::kNoParent; above = nodes[above].parent) {
            if (!motions[above].still) uppermost = above;
        }
        if (uppermost == Model::kNoParent) return hold(Math::TransformPoint(rest[node], offset), radius);
        float reach = Math::Length(offset) + radius;
        for (std::uint32_t below = node; below != uppermost; below = nodes[below].parent) reach += motions[below].Length();
        const std::uint32_t parent = nodes[uppermost].parent;
        for (const Math::Vec3& place : motions[uppermost].places) {
            hold(parent == Model::kNoParent ? place : Math::TransformPoint(rest[parent], place), reach);
        }
    };
    for (const HitShapeDefinition& shape : shapes) {
        GYO_ASSERT(shape.kind != HitShapeDefinition::Kind::Box);
        const bool capsule = shape.kind == HitShapeDefinition::Kind::Capsule;
        if (shape.bones) {
            holdOnBone(shape.bones->from, shape.offset, shape.radius);
            if (capsule) holdOnBone(shape.bones->to, shape.offsetTo, shape.radius);
        } else {
            hold(shape.offset, shape.radius);
            if (capsule) hold(shape.offsetTo, shape.radius);
        }
    }
    around.radius += kSlack;
    return around;
}

MonsterRig::Struck StruckBodyOf(const MonsterModel& model, const std::vector<HitShapeDefinition>& shapes) {
    const std::vector<Model::Node>& nodes = model.body->nodes;
    std::vector<bool> needed(nodes.size(), false);
    const auto need = [&](const std::uint32_t node) {
        for (std::uint32_t above = node; above != Model::kNoParent; above = nodes[above].parent) needed[above] = true;
    };
    for (const HitShapeDefinition& shape : shapes) {
        if (!shape.bones) continue;
        need(shape.bones->from);
        need(shape.bones->to);
    }
    // Where each is among those kept.
    std::vector<std::uint32_t> kept(nodes.size(), Model::kNoParent);
    auto body = std::make_shared<Model::ModelData>();
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (!needed[i]) continue;
        kept[i] = static_cast<std::uint32_t>(body->nodes.size());
        Model::Node& node = body->nodes.emplace_back(nodes[i]);
        if (node.parent != Model::kNoParent) node.parent = kept[node.parent];
    }
    MonsterRig::Struck struck{model, shapes};
    for (Model::AnimationClip& clip : struck.model.clips) {
        clip.nodeCount = static_cast<std::uint32_t>(body->nodes.size());
        std::erase_if(clip.tracks, [&needed](const Model::Track& track) { return !needed[track.node]; });
        for (Model::Track& track : clip.tracks) track.node = kept[track.node];
    }
    // (Its feet are what its stride was told from.)
    struck.model.feet.clear();
    struck.model.body = std::move(body);
    for (HitShapeDefinition& shape : struck.shapes) {
        if (shape.bones) shape.bones = HitShapeDefinition::Bones{kept[shape.bones->from], kept[shape.bones->to]};
    }
    return struck;
}

namespace {

// PoseMonster, on the kind's model or on so much of it.
const std::vector<Model::LocalTransform>& Pose(const CharacterDefinition& kind, const MonsterModel& model, const PoseMoment& moment, MonsterPoser& poser) {
    const std::vector<Model::Node>& nodes = model.body->nodes;
    const double stepSeconds = static_cast<double>(moment.stepNanoseconds) * 1e-9;
    const double fade = model.fadeSeconds;
    const auto begun = [&moment](const std::optional<std::uint64_t>& step) { return step && static_cast<double>(*step) <= moment.step; };
    // The dead are in what they were in as they died.
    const double at = begun(moment.died) ? static_cast<double>(*moment.died) : moment.step;
    const auto since = [stepSeconds](const std::uint64_t from, const double to) { return (to - static_cast<double>(from)) * stepSeconds; };
    poser.local.resize(nodes.size());
    poser.layer.resize(nodes.size());
    // The clip at a second of it, over what is there by so much.
    const auto lay = [&](const std::uint32_t clip, const double seconds, const float weight) {
        if (weight <= 0.0F) return;
        std::vector<Model::LocalTransform>& into = weight < 1.0F ? poser.layer : poser.local;
        Model::SampleClip(nodes, model.clips[clip], static_cast<float>(seconds), Model::Wrap::Clamp, into);
        if (weight < 1.0F) Model::Blend(poser.local, poser.layer, weight, poser.local);
    };

    // Side by side, each a part of the round behind the last: the golden ratio's, of which no few make a whole one.
    constexpr double kApart = 0.6180339887498949;
    const double breath = model.clips[model.stand].duration;
    const double stood = at * stepSeconds + std::fmod(static_cast<double>(moment.number) * kApart, 1.0) * breath;
    // How it goes is mixed by itself first, and stands over that by as much as it does not go.
    const float going = model.walk ? moment.walking : 0.0F;
    if (going > 0.0F) {
        const auto gait = [&](const std::uint32_t clip, const float weight) { lay(clip, static_cast<double>(moment.round) * model.clips[clip].duration, weight); };
        const float running = model.run ? moment.running : 0.0F;
        if (running < 1.0F) gait(*model.walk, 1.0F);
        if (model.run) gait(model.run->clip, running);
    }
    lay(model.stand, breath > 0.0 ? std::fmod(stood, breath) : 0.0, 1.0F - going);

    if (model.hurt && begun(moment.hurt)) {
        const double length = model.clips[*model.hurt].duration;
        const double gone = since(*moment.hurt, at);
        const double turn = std::min(fade, length / 2.0);
        if (gone < length) lay(*model.hurt, gone, std::min(Share(gone, turn), Share(length - gone, turn)));
    }

    if (moment.act && moment.act->attack < kind.monster->attacks.size() && kind.monster->attacks[moment.act->attack]) {
        const MonsterModel::Attack& attack = model.attacks[*kind.monster->attacks[moment.act->attack]];
        const sim::AttackSteps steps = sim::StepsOf(kind.attacks[moment.act->attack], moment.stepNanoseconds);
        const double windup = static_cast<double>(steps.strike) * stepSeconds;
        const double whole = static_cast<double>(steps.over) * stepSeconds;
        const double recovery = whole - windup;
        const double seen = moment.act->step.value_or(moment.step);
        const double gone = since(moment.act->since, begun(moment.died) ? std::min(seen, at) : seen);
        if (gone >= 0.0 && gone < whole) {
            const double length = model.clips[attack.clip].duration;
            double seconds = gone;
            if (attack.strike) {
                const double strike = *attack.strike;
                seconds = gone < windup ? strike * (gone / windup) : strike + (length - strike) * ((gone - windup) / recovery);
            }
            lay(attack.clip, seconds, std::min(Share(gone, std::min(fade, windup / 2.0)), Share(whole - gone, std::min(fade, recovery / 2.0))));
        }
    }

    // What is left of the dead one is there as long at least, to fall from.
    if (model.fall && begun(moment.died)) {
        const double gone = since(*moment.died, moment.step);
        lay(*model.fall, gone, Share(gone, std::min(fade, kLeastRemainsSeconds)));
    }
    return poser.local;
}

} // namespace

const std::vector<Model::LocalTransform>& PoseMonster(const CharacterDefinition& kind, const PoseMoment& moment, MonsterPoser& poser) {
    GYO_ASSERT(kind.monster != nullptr && "a kind without a model has no pose");
    return Pose(kind, *kind.monster->model, moment, poser);
}

std::vector<HitShape> PlaceStruck(const CharacterDefinition& kind, const PoseMoment& moment, const Math::Vec3& feet, const float yaw, MonsterPoser& poser) {
    GYO_ASSERT(kind.monster != nullptr && "a kind without a model has no pose");
    const MonsterRig::Struck& struck = kind.monster->struck;
    ModelSpace(struck.model, Pose(kind, struck.model, moment, poser), poser.nodes);
    return PlaceHitShapes(struck.shapes, &poser.nodes, feet, yaw);
}

std::vector<HitShape> PlaceFallen(const CharacterDefinition& kind) {
    if (!kind.monster || !kind.monster->model->fall) return {};
    if (std::ranges::none_of(kind.monster->shapes, [](const HitShapeDefinition& shape) { return shape.bones.has_value(); })) return {};
    // In steps of a second: looked at when both the fall and what mixes it in are over.
    const MonsterModel& model = *kind.monster->model;
    const PoseMoment over{.step = model.clips[*model.fall].duration + model.fadeSeconds, .stepNanoseconds = 1'000'000'000, .died = 0};
    MonsterPoser poser;
    return PlaceStruck(kind, over, {}, 0.0F, poser);
}

} // namespace object_fps_pvp::character
