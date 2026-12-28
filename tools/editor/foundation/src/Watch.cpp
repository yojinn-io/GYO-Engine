#include "editor/foundation/Watch.hpp"

#include "engine/os/Files.hpp"

namespace editor {

SeenFile See(std::string path) {
    SeenFile seen{std::move(path), {}};
    const auto status = GYO::Engine::OS::Files::Stat(seen.path);
    if (status) seen.as.emplace(status->sizeBytes, status->modifiedSinceUnixEpoch);
    return seen;
}

bool Watch::Look(const Clock::time_point now) {
    if (looked_ && now - *looked_ < kEvery) return false;
    looked_ = now;
    bool changed = false;
    for (SeenFile& file : files_) {
        SeenFile seen = See(file.path);
        changed |= seen != file;
        file = std::move(seen);
    }
    return changed;
}

} // namespace editor
