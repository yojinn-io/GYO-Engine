#include "StrictJson.hpp"

#include <algorithm>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

bool Listed(const std::initializer_list<std::string_view> names, const std::string_view name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

} // namespace

std::string At(const std::string& where, const std::string_view member) {
    return where.empty() ? std::string(member) : where + "." + std::string(member);
}

std::string At(const std::string& where, const std::size_t index) { return where + "[" + std::to_string(index) + "]"; }

StrictReader::StrictReader(const ErrorCode code, std::string prefix, std::string root)
    : code_(code), prefix_(std::move(prefix)), root_(std::move(root)) {}

Error StrictReader::Invalid(std::string message, const std::string& where) const {
    return Error::Make(code_, std::move(message), prefix_ + where);
}

Result<Json::ObjectView> StrictReader::ObjectWith(const Json::Value value, const std::string& where,
                                                  const std::initializer_list<std::string_view> required,
                                                  const std::initializer_list<std::string_view> optional) const {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where.empty() ? root_ : where));
    for (const Json::Member member : *object) {
        if (!Listed(required, member.key) && !Listed(optional, member.key)) {
            return Base::Err(Invalid("a member this version does not have", At(where, member.key)));
        }
    }
    for (const std::string_view name : required) {
        if (!object->Find(name)) return Base::Err(Invalid("missing", At(where, name)));
    }
    return *object;
}

Result<std::string> StrictReader::StringAt(const Json::ObjectView object, const std::string_view name,
                                           const std::string& where) const {
    const auto text = object.Find(name)->AsString();
    if (!text) return Base::Err(Invalid("not a string", At(where, name)));
    return std::string(*text);
}

Result<std::uint64_t> StrictReader::UintAt(const Json::ObjectView object, const std::string_view name,
                                           const std::string& where) const {
    const auto number = object.Find(name)->AsUint64();
    if (!number) return Base::Err(Invalid("not a non-negative integer", At(where, name)));
    return *number;
}

Result<Json::ArrayView> StrictReader::ArrayAt(const Json::ObjectView object, const std::string_view name,
                                              const std::string& where) const {
    const auto array = object.Find(name)->AsArray();
    if (!array) return Base::Err(Invalid("not an array", At(where, name)));
    return *array;
}

Result<Json::ObjectView> StrictReader::ObjectAt(const Json::ObjectView object, const std::string_view name,
                                                const std::string& where) const {
    const auto member = object.Find(name)->AsObject();
    if (!member) return Base::Err(Invalid("not an object", At(where, name)));
    return *member;
}

} // namespace asset_builder::detail
