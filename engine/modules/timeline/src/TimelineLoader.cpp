#include "engine/timeline/TimelineLoader.hpp"

#include <set>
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
    Timeline timeline = std::move(parsed).value();
    std::set<std::string_view> declared;
    for (const Track& track : timeline.Data().tracks) {
        const Segments* segments = BodyOf<Segments>(track);
        if (segments == nullptr) continue;
        for (const Segment& segment : *segments) {
            if (declared.insert(segment.asset).second) context.ReferenceUntyped(Asset::AssetId(segment.asset));
        }
    }
    return timeline;
}

} // namespace GYO::Engine::Timeline
