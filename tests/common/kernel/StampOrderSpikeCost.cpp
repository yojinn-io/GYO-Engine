// SPIKE (not for merge): rough cost of one sync point with N despawns of live
// entities. Uses only the public API, so the same file builds on the base branch
// too; the stamp rule is switched by the environment (GYO_SPIKE_BIRTH=i|ii), read
// when the World is made. Run with --test-case="spike stamp order cost*" -s.

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace WorldTest;

inline std::uint32_t& CostN() {
    static std::uint32_t n = 0;
    return n;
}

SystemResult CostDespawnsAll(Despawn d) {
    for (EntityId id = 1; id <= CostN(); ++id) {
        if (auto r = d.Entity(id); !r) return r;
    }
    return Ok();
}

} // namespace

TEST_CASE("spike stamp order cost: one sync point with N despawns of live entities") {
    const char* birth = std::getenv("GYO_SPIKE_BIRTH");
    MESSAGE("GYO_SPIKE_BIRTH=" << std::string(birth ? birth : "(unset)") << " sizeof(Record)=" << sizeof(GYO::Kernel::Detail::Record));
    for (const std::uint32_t n : {100U, 10000U}) {
        CostN() = n;
        std::vector<std::int64_t> samples;
        for (int rep = 0; rep < 21; ++rep) {
            auto rig = MakeRig([](Registrar& r) {
                Data(r);
                r.AddSystem<&CostDespawnsAll>(B("D", "A"));
            }, false);
            for (EntityId id = 1; id <= n; ++id) rig->world().Insert(id, Tag{static_cast<std::int32_t>(id)});
            const auto start = std::chrono::steady_clock::now();
            const auto result = rig->Run();
            const auto end = std::chrono::steady_clock::now();
            REQUIRE(static_cast<bool>(result));
            REQUIRE(rig->world().Entities().empty());
            samples.push_back(std::chrono::duration_cast<std::chrono::microseconds>(end - start).count());
        }
        std::sort(samples.begin(), samples.end());
        MESSAGE("N=" << n << " Run median us=" << samples[samples.size() / 2] << " min=" << samples.front()
                     << " max=" << samples.back());
    }
}
