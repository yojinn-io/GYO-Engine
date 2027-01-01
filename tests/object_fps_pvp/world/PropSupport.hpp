#pragma once

// A scene's props (world/Props.hpp) as a test's scene says them: of the models the content has, or of boxes the test gives.

#include "PortalRoomSupport.hpp"

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline constexpr const char* kCrate = "object_fps_pvp.model.prop.crate";
inline constexpr const char* kTable = "object_fps_pvp.model.prop.table";

inline std::string PropObject(const std::uint32_t id, const std::string& model, const Math::Vec3& at, const float yaw = 0.0F) {
    return ObjectOf(id, PW::kPropsKind, R"({"model": ")" + model + R"(", "at": )" + Three(at) + R"(, "yaw": )" + std::to_string(yaw) + "}");
}

// Models that take up these boxes.
inline PW::PropModels Boxed(std::map<std::string, std::vector<Math::Aabb>> models) {
    return [models = std::move(models)](const std::string& id, const std::string&) {
        const auto found = models.find(id);
        if (found == models.end()) throw std::runtime_error("the test has no model " + id);
        return std::make_shared<const PW::PropModel>(PW::PropModel{found->second});
    };
}

} // namespace object_fps_pvp::test
