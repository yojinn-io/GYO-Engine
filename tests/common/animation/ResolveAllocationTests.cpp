// Resolve allocates nothing once its fades and plan are made (animation.zh-Hant.md section 2.3, AN-4): it runs each
// step for each player in a match. This file replaces the global operator new and delete for the whole test executable: they
// count, on the calling thread only.
#include "doctest/doctest.h"

#include <cstddef>
#include <cstdlib>
#include <new>

#include "AnimationSupport.hpp"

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

using namespace GYO::Test::Animation;

TEST_CASE("Resolve allocates nothing: switching rules and filling and dropping fades at full capacity") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 2);
    A::PlaybackPlan plan = A::MakePlan(profile, 2);
    // The inputs, made before counting.
    Input idle(profile);
    Input firing(profile);
    firing.Set("firing", "yes").Param("run", 0.5F);
    Input hit(profile);
    hit.Set("hit", "body").Set("stance", "crouch");
    Input dead(profile);
    dead.Set("life", "dead");
    const Input* const sequence[] = {&idle, &firing, &hit, &firing, &idle, &hit, &dead, &idle};
    std::size_t fullest = 0;
    allocations = 0;
    double now = 0.0;
    for (int round = 0; round < 4; ++round) {
        for (const Input* input : sequence) {
            A::Resolve(profile, input->At(now), fades, plan);
            for (const A::LayerFade& layer : fades.layers) fullest = fullest < layer.count ? layer.count : fullest;
            now += 0.01;
        }
    }
    std::size_t counted = allocations;
    CHECK(counted == 0);
    // The sequence filled a layer: the count above saw fades dropped at full capacity.
    CHECK(fullest == fades.capacity);
    // Copies run on without allocating either.
    A::LayerFades fadesCopy = fades;
    A::PlaybackPlan planCopy = plan;
    allocations = 0;
    for (const Input* input : sequence) {
        A::Resolve(profile, input->At(now), fadesCopy, planCopy);
        now += 0.01;
    }
    counted = allocations;
    CHECK(counted == 0);
}

TEST_CASE("The allocation count sees an allocation (positive control)") {
    allocations = 0;
    A::PlaybackPlan grown;
    grown.layers.resize(3);
    CHECK(allocations > 0);
}
