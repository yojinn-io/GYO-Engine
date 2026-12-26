#pragma once

// The gyo.timeline loader: asset type "timeline", format json
// (docs/architecture/target/v2/timeline.zh-Hant.md section 3). Load reads the
// document with ParseTimeline and declares the asset id each segment names as
// an untyped reference (LoadContext::ReferenceUntyped), each id once, in track
// and segment order: the timeline does not know their types (a sound, a
// model), the catalog does. So a store holds a loaded timeline's segment assets
// and its readiness covers them; the one who plays a segment reads what it
// names by its own type. Curves and markers declare nothing. No settings. A
// product registers it with AssetLoaderRegistry::Register<TimelineLoader>().

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/timeline/TimelineCodec.hpp"

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Timeline::Timeline> {
    static constexpr std::string_view value = "timeline";
};

namespace GYO::Engine::Timeline {

struct TimelineSettings final {
    [[nodiscard]] friend bool operator==(const TimelineSettings&, const TimelineSettings&) = default;
};

class TimelineLoader final {
public:
    using Output = Timeline;
    using Settings = TimelineSettings;
    using Code = TimelineFileCode;

    static constexpr std::string_view kTypeName = "timeline";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{16} * 1024u * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    // A failure's detail names the asset, its path and ParseTimeline's detail.
    [[nodiscard]] Base::Result<Timeline, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                         const Settings& settings,
                                                                         Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<TimelineLoader>);

} // namespace GYO::Engine::Timeline
