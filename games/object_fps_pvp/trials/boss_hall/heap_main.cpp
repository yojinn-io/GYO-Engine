// The boxes a player walks round, for make_content.py: x, z, half width, height of each monitor on the floor.
//   c++ -std=c++20 -O2 heap_main.cpp -o heap;  heap > boxes.txt
#include "heap.hpp"

#include <cstdio>

int main() {
    const auto all = BossHall::AllMonitors();
    for (const auto& m : all) {
        if (!m.loose || m.width < 0.5F) continue;
        const float deep = m.depth / 2;
        std::printf("%.3f %.3f %.3f %.3f\n", static_cast<double>(m.at[0] - m.normal[0] * deep), static_cast<double>(m.at[2] - m.normal[2] * deep),
                    static_cast<double>(m.width * 0.45F), static_cast<double>(m.at[1] + m.height / 2));
    }
    std::fprintf(stderr, "%zu monitors\n", all.size());
}
