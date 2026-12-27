#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor {

// Files that others may change while they are open here, by their size and time: what they hold now is for the one who
// is told to find out. Engine's FileWatch is only in builds for development.
class Watch final {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds kEvery{1};

    // From how they are now; one that is not there may come.
    explicit Watch(std::vector<std::string> paths);

    // To be called again and again; it looks once in kEvery. Whether one is another than at the last look.
    [[nodiscard]] bool Look(Clock::time_point now);

private:
    using Seen = std::vector<std::optional<std::pair<std::uint64_t, std::chrono::nanoseconds>>>;
    [[nodiscard]] Seen See() const;

    std::vector<std::string> paths_;
    Seen seen_;
    std::optional<Clock::time_point> looked_;
};

} // namespace editor
