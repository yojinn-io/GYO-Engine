#include "engine/animation/ProfileLoader.hpp"

#include <string>
#include <utility>

namespace GYO::Engine::Animation {
namespace {

template <class T>
Base::Result<T, Asset::LoaderFailure<ProfileFileCode>> Named(Base::Result<T, ProfileFileFailure> parsed,
                                                             Asset::LoadContext& context) {
    if (!parsed) {
        const ProfileFileFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(Asset::LoaderFailure<ProfileFileCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

std::string_view Text(const std::span<const std::byte> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

} // namespace

Base::Result<ProfileSettings, Asset::LoaderFailure<ProfileFileCode>> ProfileLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return ProfileSettings{};
}

Base::Result<ProfileDocument, Asset::LoaderFailure<ProfileFileCode>> ProfileLoader::Load(
    const std::span<const std::byte> bytes, const ProfileSettings&, Asset::LoadContext& context) const {
    return Named(ParseProfile(Text(bytes)), context);
}

Base::Result<ProfileSettings, Asset::LoaderFailure<ProfileFileCode>> RulesLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return ProfileSettings{};
}

Base::Result<RulesDocument, Asset::LoaderFailure<ProfileFileCode>> RulesLoader::Load(
    const std::span<const std::byte> bytes, const ProfileSettings&, Asset::LoadContext& context) const {
    return Named(ParseRules(Text(bytes)), context);
}

} // namespace GYO::Engine::Animation
