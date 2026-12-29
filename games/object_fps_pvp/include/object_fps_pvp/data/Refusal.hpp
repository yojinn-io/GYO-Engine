#pragma once

#include "object_fps_pvp/data/Words.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace object_fps_pvp::data {

// What keeps a file of the content, or one object of a scene, from being read.
struct Refusal final {
    // The object's id. None: the file itself, or an object without an id a scene may give.
    std::optional<std::uint32_t> object{};
    // The member of the file or of the object's data, one inside another behind its name ("respawn.seconds"). It may be
    // one that is not taken; empty: no one member.
    std::string member{};
    // For who makes it, when there are words for it.
    std::optional<Words> message{};
    // What was wrong, for a log.
    std::string detail{};
    // Nothing is known to be wrong with it: what it names is in this file (from the content's root), which does not read.
    std::optional<std::string> because{};
};

// ... and the file it is, from the content's root; its folder when it is not known which of them.
struct FileRefusal final {
    std::string path;
    Refusal what;
};

} // namespace object_fps_pvp::data
