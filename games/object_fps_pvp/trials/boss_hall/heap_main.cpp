// For make_content.py: first the hall (its arena, its middle in the map, its radius, half the doll's foot, how high that is; then the numbers of its rooms, two lines), then the
// boxes a player walks round: x, z, half its size along each, height of each monitor on the floor.
//   c++ -std=c++20 -O2 heap_main.cpp -o heap;  heap 0 > boxes_0.txt  (which of kSizes)
#include "heap.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iterator>

int main(const int count, char** arguments) {
    const std::size_t which = count > 1 ? static_cast<std::size_t>(std::atoi(arguments[1])) : 0;
    if (which >= std::size(BossHall::kSizes)) return 1;
    const BossHall::Size& size = BossHall::kSizes[which];
    const auto all = BossHall::AllMonitors(size.radius);
    constexpr auto& n = BossHall::kNumbers;
    std::printf("%s %.3f %.3f %.3f %.3f %.3f\n", size.arena, static_cast<double>(BossHall::kMiddleInMap[0]), static_cast<double>(BossHall::kMiddleInMap[2]), static_cast<double>(size.radius),
                static_cast<double>(n.dollHeight / 4), static_cast<double>(n.dollHeight * 0.8F));
    std::printf("%.3f %.3f %.3f %.3f\n", static_cast<double>(BossHall::kHalfWide), static_cast<double>(BossHall::kRoomHalf), static_cast<double>(BossHall::kPanel), static_cast<double>(BossHall::kDoorHigh));
    std::printf("%d %.3f %.3f %.3f\n", BossHall::kRooms, static_cast<double>(BossHall::kDeep), static_cast<double>(BossHall::kHeapDeep), static_cast<double>(BossHall::kStart));
    for (const auto& m : all) {
        if (!m.loose || m.width < 0.5F) continue;
        const float deep = m.depth / 2;
        const auto half = [&](const std::size_t axis) { return static_cast<double>(0.9F * (std::abs(m.right[axis]) * m.width / 2 + std::abs(m.normal[axis]) * deep)); };
        std::printf("%.3f %.3f %.3f %.3f %.3f\n", static_cast<double>(m.at[0] - m.normal[0] * deep), static_cast<double>(m.at[2] - m.normal[2] * deep),
                    half(0), half(2), static_cast<double>(m.at[1] + m.height / 2));
    }
    std::fprintf(stderr, "%zu monitors\n", all.size());
}
