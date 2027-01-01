#pragma once

// The look trial of a round hall of stacked tube monitors (v8-product-pvp-boss-hall-trial): where each monitor is. Alone,
// without the Engine: the picture (hall.hpp) and the map's walls (heap_main.cpp, make_content.py) are made of the same heap.
// Metres, y up, left-handed; the hall's middle is the origin, its door at z = -radius.

#include "numbers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace BossHall {

using V3 = std::array<float, 3>;
inline constexpr V3 kMiddleInMap{32.0F, 0.0F, 40.0F};
inline constexpr float kPi = 3.14159265F;

// dead: 0 takes part in everything, 1 dark while the screens show whatever they like, 2 always dark (behind the others).
struct Monitor final {
    V3 at{}, normal{}, right{}, up{};  // the middle of its front; the viewer's right and up (of its picture, when it lies on its side)
    float width = 0, height = 0, depth = 0;  // along right and up
    std::uint32_t seed = 0;
    int dead = 0;
    bool always = false;  // it is on while the hall is dark
    bool loose = false;  // on the floor: something to walk round
};

inline V3 Cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
inline V3 Unit(const V3& a) {
    const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    return {a[0] / l, a[1] / l, a[2] / l};
}
inline V3 Along(const V3& a, const V3& b, const float k) { return {a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k}; }

class Dice final {
public:
    explicit Dice(const std::uint64_t seed) : state_(seed) {}
    float operator()() {
        state_ = state_ * 16807U % 2147483647U;
        return static_cast<float>(static_cast<double>(state_) / 2147483647.0);
    }
    std::uint32_t Seed() { return 1U + static_cast<std::uint32_t>((*this)() * 65000.0F); }

private:
    std::uint64_t state_;
};

// pitch: leaning back. side: it lies on its side, its picture with it.
inline Monitor Placed(const V3& at, V3 normal, const float pitch, const float roll, float width, float height, const float depth, const bool side) {
    const V3 level = Unit(Cross(normal, {0, 1, 0}));
    normal = Unit({normal[0] * std::cos(pitch), std::sin(pitch), normal[2] * std::cos(pitch)});
    const V3 above = Cross(level, normal);
    V3 right = Along({level[0] * std::cos(roll), level[1] * std::cos(roll), level[2] * std::cos(roll)}, above, std::sin(roll));
    V3 up = Along({above[0] * std::cos(roll), above[1] * std::cos(roll), above[2] * std::cos(roll)}, level, -std::sin(roll));
    if (side) {
        const V3 was = right;
        right = up;
        up = {-was[0], -was[1], -was[2]};
        std::swap(width, height);
    }
    Monitor m;
    m.at = at;
    m.normal = normal;
    m.right = right;
    m.up = up;
    m.width = width;
    m.height = height;
    m.depth = depth;
    return m;
}

// Monitors of every size thrown on a heap round the hall: each lands on the lowest place there is, askew, and sticks out as
// far as it likes. back: the layer behind, which only fills what would be a hole.
inline void Heap(std::vector<Monitor>& all, const std::uint64_t seed, const float hall, const bool back) {
    Dice dice(seed);
    const float radius = back ? hall + 0.75F : hall;
    constexpr float kStep = 0.1F;
    const int n = static_cast<int>(std::lround(2.0F * kPi * hall / kStep));
    std::vector<float> filled(static_cast<std::size_t>(n)), top(static_cast<std::size_t>(n));
    const auto at = [n](const int i) { return static_cast<std::size_t>(((i % n) + n) % n); };
    const auto door = [n](const int i) {
        const int k = ((i % n) + n) % n;
        return static_cast<float>(std::min(k, n - k)) * kStep < 2.1F;
    };
    const float a = dice() * 6, b = dice() * 6, c = dice() * 6;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n) * 2 * kPi;
        top[at(i)] = kNumbers.top - (back ? 0.6F : 0.0F) + 1.5F * std::sin(3 * t + a) + 0.9F * std::sin(7 * t + b) + 0.5F * std::sin(17 * t + c);
        if (door(i)) filled[at(i)] = 3.4F;
    }
    const auto put = [&](const int from, const int cells, const float w, const float h, const float base, const bool side) {
        const float roll = (dice() - 0.5F) * (dice() < 0.2F ? 0.42F : 0.13F);
        const float middle = (static_cast<float>(from) + static_cast<float>(cells) / 2) / static_cast<float>(n) * 2 * kPi - kPi / 2;
        const float r1 = dice(), r2 = dice();
        const float r = back ? radius : radius - r1 * r2 * 1.3F - 0.1F;
        const float yaw = middle + (dice() - 0.5F) * (dice() < 0.25F ? 0.9F : 0.3F);
        const float pitch = -0.02F + (dice() - 0.5F) * 0.16F;
        Monitor m = Placed({std::cos(middle) * r, base + h / 2, std::sin(middle) * r}, {-std::cos(yaw), 0, -std::sin(yaw)}, pitch, roll, w * 0.97F, h * 0.97F,
                           std::clamp(w * 0.8F, 0.35F, 1.1F), side);
        m.seed = dice.Seed();
        m.dead = back ? 2 : dice() < 0.1F ? 1 : 0;
        all.push_back(m);
        const float reached = base + h * (0.97F + std::abs(roll) * 0.15F);
        for (int k = 0; k < cells; ++k) filled[at(from + k)] = reached;
    };
    for (int turn = 0; turn < 9000; ++turn) {
        int lowest = -1;
        float best = 99;
        const int start = static_cast<int>(dice() * static_cast<float>(n));
        for (int k = 0; k < n; ++k) {
            const std::size_t i = at(start + k);
            if (filled[i] < top[i] && filled[i] < best - 0.25F) {
                best = filled[i];
                lowest = static_cast<int>(i);
            }
        }
        if (lowest < 0) break;
        // The valley it falls into: its left end, and how wide it is.
        int left = lowest, run = 1;
        while (run < 30 && std::abs(filled[at(left - 1)] - best) < 0.22F && !door(left - 1)) { --left; ++run; }
        int right = lowest;
        while (run < 60 && std::abs(filled[at(right + 1)] - best) < 0.22F) { ++right; ++run; }
        const float q = dice();
        float w = best < 4 && q < 0.16F ? 1.7F + dice() * 0.8F : q < 0.38F ? 1.05F + dice() * 0.5F : q < 0.75F ? 0.6F + dice() * 0.4F : 0.34F + dice() * 0.24F;
        w *= kNumbers.size;
        const float valley = static_cast<float>(run) * kStep;
        if (valley < w * 1.35F) w = std::max(0.3F, valley);
        const bool side = dice() < 0.08F;
        float h = w * (0.74F + dice() * 0.14F);
        if (side) std::swap(w, h);
        int cells = std::max(2, static_cast<int>(std::lround(w / kStep)));
        float base = 0;
        for (int k = 0; k < cells; ++k) base = std::max(base, filled[at(left + k)]);
        if (base - best > 0.5F && cells > 4) {
            cells = std::max(2, cells / 2);
            w = static_cast<float>(cells) * kStep;
            h = w * 0.8F;
            base = 0;
            for (int k = 0; k < cells; ++k) base = std::max(base, filled[at(left + k)]);
            put(left, cells, w, h, base, false);
        } else {
            put(left, cells, w, h, base, side);
        }
    }
    if (back) return;
    // What rolled down, before the heap.
    for (int i = 0; i < static_cast<int>(kNumbers.loose * hall); ++i) {
        const float t = 0.42F + dice() * (2 * kPi - 0.84F) - kPi / 2;
        const float w = 0.4F + dice() * dice() * 1.5F, h = w * 0.8F, r = hall - 1.6F - dice() * dice() * 3.4F;
        const float yaw = t + (dice() - 0.5F) * 1.7F;
        Monitor m = Placed({std::cos(t) * r, h / 2 + 0.02F, std::sin(t) * r}, {-std::cos(yaw), 0, -std::sin(yaw)}, dice() * 0.3F, (dice() - 0.5F) * 0.4F, w, h, w * 0.8F, false);
        m.seed = dice.Seed();
        m.dead = dice() < 0.25F ? 1 : 0;
        m.loose = true;
        all.push_back(m);
    }
}

// What shuts the way in behind the player: four rows of four, in the order they fall.
inline std::vector<Monitor> GateMonitors(const float hall) {
    std::vector<Monitor> all;
    Dice dice(4711);
    for (int i = 0; i < 16; ++i) {
        const float w = 1.08F + dice() * 0.3F, x = (static_cast<float>(i % 4) - 1.5F) * 1.05F + (dice() - 0.5F) * 0.1F;
        Monitor m = Placed({x, (static_cast<float>(i / 4) + 0.5F) * 0.88F, 0.1F - hall + dice() * 0.5F}, Unit({(dice() - 0.5F) * 0.5F, 0, 1}), 0, (dice() - 0.5F) * 0.3F, w, 0.9F + dice() * 0.14F, 0.6F, false);
        m.seed = dice.Seed();
        m.always = true;
        all.push_back(m);
    }
    return all;
}

// At the corner of the way in, seen from its far end: the only light there.
inline void Guide(std::vector<Monitor>& all, const float hall) {
    Dice dice(99);
    constexpr std::array<std::array<float, 4>, 4> kPlaces{{{0.9F, 0.42F, 7.7F, 0.95F}, {0.75F, 1.15F, 7.75F, 0.75F}, {0.6F, 0.28F, 6.75F, 0.6F}, {0.5F, 1.72F, 7.7F, 0.5F}}};  // width, height of its middle, outwards, depth
    for (const auto& p : kPlaces) {
        Monitor m = Placed({-1.35F, p[1], -hall - p[2]}, Unit({1, 0, (dice() - 0.3F) * 0.5F}), 0, (dice() - 0.5F) * 0.12F, p[0], p[0] * 0.84F, p[3] * 0.7F, false);
        m.seed = dice.Seed();
        m.always = m.loose = true;
        all.push_back(m);
    }
}

inline std::vector<Monitor> AllMonitors(const float hall) {
    std::vector<Monitor> all;
    Heap(all, 77, hall, true);
    Heap(all, 20270101, hall, false);
    Guide(all, hall);
    return all;
}

// Where a monitor is on the bar that goes round the hall from the door, by the left: 0 to 100.
inline float OnTheBar(const V3& at) {
    const float turn = (-kPi / 2 - std::atan2(at[2], at[0])) / (2 * kPi);
    return (turn - std::floor(turn)) * 100.0F;
}

} // namespace BossHall
