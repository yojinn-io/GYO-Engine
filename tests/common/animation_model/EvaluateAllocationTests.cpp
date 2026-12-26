// Evaluate allocates nothing once its scratch is made (animation.zh-Hant.md section 7.3): it runs each step for each
// player in a match. This file replaces the global operator new and delete for the whole test executable: they
// count, on the calling thread only.
#include "doctest/doctest.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <new>

#include "AnimationModelSupport.hpp"

namespace {

thread_local std::size_t allocations = 0;

void* Allocate(const std::size_t size) {
    ++allocations;
    if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    throw std::bad_alloc();
}

} // namespace

void* operator new(const std::size_t size) { return Allocate(size); }
void* operator new[](const std::size_t size) { return Allocate(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

using namespace GYO::Test::AnimationModel;

TEST_CASE("Evaluate allocates nothing: overrides fading between masks, a 1D blend, an additive entry, a weighted layer") {
    Pool pool;
    const Mth::Vec3 x{1.0F, 0.0F, 0.0F};
    pool.clips.push_back(Pose("Base", 10.0F, 4.0F));
    pool.clips.push_back(Pose("Old", 40.0F, -7.0F));
    pool.clips.push_back(Pose("New", -35.0F, 9.0F));
    pool.clips.push_back(Clip("Hunch", 1.0F, {Turning(kSpine, x, 0.0F, 60.0F, 1.0F)}));
    pool.clips.push_back(Clip("Rise", 1.0F, {Moving(kSpine, {0.0F, 0.2F, 0.0F}, {0.0F, 0.6F, 0.0F}, 1.0F)}));
    pool.clips.push_back(Clip("Lean", 1.0F, {Turning(kHead, x, 0.0F, 20.0F, 1.0F)}));
    const std::string text = ProfileText(
        R"({"name":"act","values":["none","old","new"]})",
        R"({"name":"base","required":true},{"name":"gait","weight":{"param":"move"}},{"name":"action","fade_seconds":0.1},)"
        R"({"name":"lean","blend":"additive","mask":"SoftUpper"})",
        R"({"id":"base.pose","layer":"base","source":)" + Source("Base") +
            R"(},{"id":"gait.blend","layer":"gait","source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"lib","clip":"Hunch"}},{"at":1,"clip":{"library":"lib","clip":"Rise"}}]},"time":{"mode":"phase","clock":"life"}}},)"
            R"({"id":"action.old","layer":"action","when":{"act":"old"},"mask":"RightSide","source":)" + Source("Old") +
            R"(},{"id":"action.new","layer":"action","when":{"act":"new"},"mask":"UpperBody","source":)" + Source("New") +
            R"(},{"id":"lean.lean","layer":"lean","reference":{"same_clip_at":0},"source":)" +
            Source("Lean", R"({"mode":"seconds","clock":"life","wrap":"loop"})") + "}",
        R"(["move","run"])");
    Rig rig(pool, text);
    Input none(rig.profile);
    none.Param("move", 0.6F).Param("run", 0.3F);
    Input old = none;
    old.Set("act", "old");
    Input next = none;
    next.Set("act", "new");
    const Input* const sequence[] = {&none, &old, &next, &old, &none, &next};
    std::size_t entries = 0;
    allocations = 0;
    double now = 0.0;
    for (int round = 0; round < 3; ++round) {
        for (const Input* input : sequence) {
            for (int step = 0; step < 6; ++step) {
                now += 0.02;
                A::Resolve(rig.profile, input->At(now), rig.fades, rig.plan);
                AM::Evaluate(rig.binding, pool.clips, rig.plan, rig.skeleton, rig.pose, rig.scratch);
                for (const A::PlanLayer& layer : rig.plan.layers) entries = std::max(entries, layer.Entries().size());
            }
        }
    }
    const std::size_t counted = allocations;
    CHECK(counted == 0);
    // Positive control: the count sees an allocation on this thread.
    allocations = 0;
    const AM::EvaluateScratch another = AM::MakeScratch(rig.binding);
    CHECK(allocations > 0);
    CHECK(another.sample.size() == kBoneCount);
    // The sequence reached layers with an old and a new rule at once.
    CHECK(entries >= 2);
}
