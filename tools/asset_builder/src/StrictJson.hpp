#pragma once

#include "asset_builder/Error.hpp"

#include "engine/json/Document.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

// Reading the JSON formats AssetBuilder reads strictly: a member a version does not have is refused, as are a member
// it needs that is not there and a value not of its kind.
namespace asset_builder::detail {

// Where a value is in a JSON file: the members and indices on the way to it, "" for the root.
[[nodiscard]] std::string At(const std::string& where, std::string_view member);
[[nodiscard]] std::string At(const std::string& where, std::size_t index);

// One format's reader: every refusal it makes has its code and names where the value is, after its prefix (the
// file's name, when the refusal is not otherwise told which file it is about).
class StrictReader final {
public:
    StrictReader(ErrorCode code, std::string prefix, std::string root);

    [[nodiscard]] Error Invalid(std::string message, const std::string& where) const;

    // The object with every required member and no member but those and the optional ones.
    [[nodiscard]] Result<GYO::Engine::Json::ObjectView> ObjectWith(GYO::Engine::Json::Value value, const std::string& where,
                                                                   std::initializer_list<std::string_view> required,
                                                                   std::initializer_list<std::string_view> optional = {}) const;

    // A member of an object ObjectWith gave, of its kind.
    [[nodiscard]] Result<std::string> StringAt(GYO::Engine::Json::ObjectView object, std::string_view name,
                                               const std::string& where) const;
    [[nodiscard]] Result<std::uint64_t> UintAt(GYO::Engine::Json::ObjectView object, std::string_view name,
                                               const std::string& where) const;
    [[nodiscard]] Result<GYO::Engine::Json::ArrayView> ArrayAt(GYO::Engine::Json::ObjectView object, std::string_view name,
                                                               const std::string& where) const;
    [[nodiscard]] Result<GYO::Engine::Json::ObjectView> ObjectAt(GYO::Engine::Json::ObjectView object, std::string_view name,
                                                                 const std::string& where) const;

private:
    ErrorCode code_;
    std::string prefix_;
    std::string root_; // what the root is called when it is not an object
};

} // namespace asset_builder::detail
