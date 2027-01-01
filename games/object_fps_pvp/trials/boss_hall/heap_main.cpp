// The boxes a player walks round, for make_content.py: x, z, half its size along each, height of each monitor on the floor.
//   c++ -std=c++20 -O2 heap_main.cpp -o heap;  heap > boxes.txt
#include "heap.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>

int main() {
    const auto all = BossHall::AllMonitors();
    for (const auto& m : all) {
        if (!m.loose || m.width < 0.5F) continue;
        const float deep = m.depth / 2;
        const auto half = [&](const std::size_t axis) { return static_cast<double>(0.9F * (std::abs(m.right[axis]) * m.width / 2 + std::abs(m.normal[axis]) * deep)); };
        std::printf("%.3f %.3f %.3f %.3f %.3f\n", static_cast<double>(m.at[0] - m.normal[0] * deep), static_cast<double>(m.at[2] - m.normal[2] * deep),
                    half(0), half(2), static_cast<double>(m.at[1] + m.height / 2));
    }
    std::fprintf(stderr, "%zu monitors\n", all.size());
}
