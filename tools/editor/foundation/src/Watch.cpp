#include "editor/foundation/Watch.hpp"

#include "engine/os/Files.hpp"

namespace editor {

Watch::Watch(std::vector<std::string> paths) : paths_(std::move(paths)), seen_(See()) {}

Watch::Seen Watch::See() const {
    Seen seen;
    for (const std::string& path : paths_) {
        const auto status = GYO::Engine::OS::Files::Stat(path);
        if (status) seen.emplace_back(std::pair(status->sizeBytes, status->modifiedSinceUnixEpoch));
        else seen.emplace_back();
    }
    return seen;
}

bool Watch::Look(const Clock::time_point now) {
    if (looked_ && now - *looked_ < kEvery) return false;
    looked_ = now;
    const Seen before = std::exchange(seen_, See());
    return seen_ != before;
}

} // namespace editor
