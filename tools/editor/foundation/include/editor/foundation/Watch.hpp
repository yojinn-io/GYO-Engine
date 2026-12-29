#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor {

// How a file was when it was looked at, none when it was not there.
struct SeenFile final {
    std::string path; // native
    std::optional<std::pair<std::uint64_t, std::chrono::nanoseconds>> as;

    [[nodiscard]] friend bool operator==(const SeenFile&, const SeenFile&) = default;
};
[[nodiscard]] SeenFile See(std::string path);

// Files that others may change while they are open here, by their size and time: what they hold now is for the one who
// is told to find out. Engine's FileWatch is only in builds for development.
class Watch final {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds kEvery{1};

    // From how they were seen, before they were read: what is written after that is not missed.
    explicit Watch(std::vector<SeenFile> files) : files_(std::move(files)) {}

    // To be called again and again; it looks once in kEvery. Whether one is another than at the last look.
    [[nodiscard]] bool Look(Clock::time_point now);

private:
    std::vector<SeenFile> files_;
    std::optional<Clock::time_point> looked_;
};

} // namespace editor
