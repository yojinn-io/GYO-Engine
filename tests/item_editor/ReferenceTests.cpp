// How a file of this machine is named: by its content path under the content root, or refused.

#include "TestSupport.hpp"

#include "item_editor/References.hpp"

#include <string>

namespace item_editor_tests {

using namespace item_editor;

TEST_CASE("a file is named by its content path under the content root, and refused when it has none") {
    const auto folder = CopyOfShipped("content-paths");
    const std::string root = Utf8(folder / "items");
    CHECK(ContentPathOf(root, Utf8(folder / "items" / "items.item_db.json")).value() == "items.item_db.json");
    CHECK(ContentPathOf(Utf8(folder), Utf8(folder / "weapons" / "nailer_v2" / "weapon.json")).value() ==
          "weapons/nailer_v2/weapon.json");
    const auto refused = [&](const std::string_view contentRoot, const std::filesystem::path& file) {
        const auto named = ContentPathOf(contentRoot, Utf8(file));
        REQUIRE_FALSE(named.has_value());
        CHECK(named.error().code == ErrorCode::InvalidReference);
        return named.error();
    };
    refused(root, folder / "weapons" / "nailer_v2" / "weapon.json"); // not under it
    CHECK(refused(root, folder / "items").message.find("content root itself") != std::string::npos);
    refused("", folder / "items" / "items.item_db.json"); // no content root
#if !defined(_WIN32)
    // A name no content path has: the detail keeps the names it came to.
    CHECK(refused(root, folder / "items" / "a:b.json").detail.ends_with("-> a:b.json"));
#endif
}

} // namespace item_editor_tests
