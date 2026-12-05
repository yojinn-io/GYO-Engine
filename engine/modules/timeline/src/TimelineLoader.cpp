#include "engine/timeline/TimelineLoader.hpp"

#include <string>
#include <utility>

namespace GYO::Engine::Timeline {

Base::Result<TimelineSettings, Asset::LoaderFailure<TimelineFileCode>> TimelineLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return TimelineSettings{};
}

Base::Result<Timeline, Asset::LoaderFailure<TimelineFileCode>> TimelineLoader::Load(
    const std::span<const std::byte> bytes, const TimelineSettings&, Asset::LoadContext& context) const {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    auto parsed = ParseTimeline(text);
    if (!parsed) {
        const TimelineFileFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(
            Asset::LoaderFailure<TimelineFileCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

} // namespace GYO::Engine::Timeline
