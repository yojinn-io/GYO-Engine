#pragma once

#include <algorithm>
#include <set>
#include <span>
#include <string>
#include <string_view>

namespace object_fps_pvp::data {

// What is read in place of the file at this path (from the content's root), which need not be there.
struct ReplacedFile final {
    std::string path;
    // Its bytes: a model's are no text.
    std::string text;
};

// The replaced files for a reader that finds its files on its own, and which of them it has asked for. The files outlive it.
class GivenFiles final {
public:
    explicit GivenFiles(const std::span<const ReplacedFile> files) : files_(files) {}

    // nullptr: this one is not given, and the one on the disk is read.
    [[nodiscard]] const std::string* Take(const std::string_view path) {
        const auto found = std::ranges::find(files_, path, &ReplacedFile::path);
        if (found == files_.end()) return nullptr;
        taken_.insert(found->path);
        return &found->text;
    }
    [[nodiscard]] const std::set<std::string>& Taken() const noexcept { return taken_; }
    // The reader cannot use the file at this path; one that is not given is no matter here.
    void Refuse(const std::string& path) { refused_.insert(path); }
    [[nodiscard]] bool IsRefused(const std::string& path) const { return refused_.contains(path); }

private:
    std::span<const ReplacedFile> files_;
    std::set<std::string> taken_;
    std::set<std::string> refused_;
};

} // namespace object_fps_pvp::data
