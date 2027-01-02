#include "object_fps_pvp/character/Stride.hpp"

#include "engine/model/Animation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace object_fps_pvp::character {

namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

std::optional<float> StrideMetres(const std::span<const Model::Node> nodes, const Model::AnimationClip& clip, const std::span<const std::uint32_t> feet,
                                  std::string& error) {
    constexpr std::size_t kMoments = 192;
    constexpr float kTreading = 0.03F;
    constexpr float kLeast = 0.1F;
    error.clear();
    for (const std::uint32_t foot : feet) {
        if (foot < nodes.size()) continue;
        error = "a foot is no node of the clip '" + clip.name + "'";
        return std::nullopt;
    }
    // By foot, where it is at each moment.
    std::vector<std::vector<Math::Vec3>> places(feet.size());
    std::vector<Model::LocalTransform> local(nodes.size());
    std::vector<Math::Matrix4> posed(nodes.size());
    for (std::size_t moment = 0; moment <= kMoments; ++moment) {
        const float seconds = clip.duration * static_cast<float>(moment) / static_cast<float>(kMoments);
        Model::SampleClip(nodes, clip, seconds, Model::Wrap::Clamp, local);
        Model::ComputeModelSpace(nodes, local, posed);
        for (std::size_t f = 0; f < feet.size(); ++f) places[f].push_back(Math::TransformPoint(posed[feet[f]], {}));
    }
    // How far each goes from one moment to the next while it treads.
    std::vector<float> steps;
    for (const std::vector<Math::Vec3>& foot : places) {
        const float lowest = std::ranges::min_element(foot, {}, &Math::Vec3::y)->y;
        for (std::size_t moment = 0; moment < kMoments; ++moment) {
            const Math::Vec3 &from = foot[moment], &to = foot[moment + 1];
            if (std::max(from.y, to.y) <= lowest + kTreading) steps.push_back(std::hypot(to.x - from.x, to.z - from.z));
        }
    }
    float stride = 0.0F;
    if (!steps.empty()) {
        std::ranges::sort(steps);
        const std::size_t half = steps.size() / 2;
        const float middle = steps.size() % 2 == 1 ? steps[half] : (steps[half - 1] + steps[half]) / 2.0F;
        stride = middle * static_cast<float>(kMoments);
    }
    if (!(stride >= kLeast)) {
        error = "the feet of the clip '" + clip.name + "' do not tread: is it the clip of a walk?";
        return std::nullopt;
    }
    return stride;
}

} // namespace object_fps_pvp::character
