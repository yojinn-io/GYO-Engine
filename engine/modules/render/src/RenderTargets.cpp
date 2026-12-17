#include "engine/render/RenderTargets.hpp"

#include <algorithm>
#include <atomic>
#include <utility>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Render {

namespace {

std::uint64_t NextTable() noexcept {
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

} // namespace

RenderTargets::RenderTargets() : table_(NextTable()) {}

Camera::CameraTarget RenderTargets::Create(const SourceTargetDesc desc) {
    if (const auto* fixed = std::get_if<TargetSize>(&desc.size)) {
        GYO_ASSERT(fixed->width > 0 && fixed->height > 0 && "a target of zero size");
    } else {
        const Camera::CameraTarget followed = std::get<Camera::CameraTarget>(desc.size);
        GYO_ASSERT((followed == Camera::kMainTarget || Find(followed) != nullptr) && "a target following an id that is not a live target");
    }
    GYO_ASSERT(next_ != 0 && "every target id has been given");
    const Camera::CameraTarget target{next_++};
    live_.emplace_back(target.id, desc);
    return target;
}

void RenderTargets::Release(const Camera::CameraTarget target) {
    const auto it = std::find_if(live_.begin(), live_.end(), [&](const auto& entry) { return entry.first == target.id; });
    GYO_ASSERT(it != live_.end() && "a release of a target that is not live");
    live_.erase(it);
}

const SourceTargetDesc* RenderTargets::Find(const Camera::CameraTarget target) const noexcept {
    for (const auto& [id, desc] : live_) {
        if (id == target.id) return &desc;
    }
    return nullptr;
}

std::optional<Camera::TargetSize> TargetSizeOf(const SourceTargetDesc& desc, const Camera::CameraTargetSizes& sizes) {
    if (const auto* fixed = std::get_if<TargetSize>(&desc.size)) {
        return Camera::TargetSize{{static_cast<std::int32_t>(fixed->width), static_cast<std::int32_t>(fixed->height)}, 1.0F};
    }
    const Camera::TargetSize* followed = sizes.Find(std::get<Camera::CameraTarget>(desc.size));
    if (followed == nullptr) return std::nullopt;
    return *followed;
}

const TextureId* TargetTextures::Find(const Camera::CameraTarget source) const noexcept {
    for (const Entry& entry : entries) {
        if (entry.source == source.id) return &entry.texture;
    }
    return nullptr;
}

void SyncTargetTextures(const RenderTargets* source, RenderTextures& textures, TargetTextures& mapped) {
    const std::uint64_t table = source != nullptr ? source->Table() : 0;
    if (table != mapped.table) {
        for (const TargetTextures::Entry& gone : mapped.entries) textures.Release(gone.texture);
        mapped.entries.clear();
        mapped.table = table;
    }
    std::vector<TargetTextures::Entry> next;
    if (source != nullptr) {
        // In id order: a followed target (made before its follower) is already in next.
        for (const auto& [id, desc] : source->Live()) {
            RenderTargetDesc made;
            made.filter = desc.filter;
            if (const auto* fixed = std::get_if<TargetSize>(&desc.size)) {
                made.size = *fixed;
            } else if (const Camera::CameraTarget followed = std::get<Camera::CameraTarget>(desc.size); followed != Camera::kMainTarget) {
                const auto of = std::find_if(next.begin(), next.end(), [&](const TargetTextures::Entry& e) { return e.source == followed.id; });
                if (of == next.end()) continue;  // it follows a target the source let go: nothing to take a size from
                made.size = FollowTarget{of->texture};
            }
            // Within one table an id is never given twice and a description never changes: the same id is the same target.
            const auto kept = std::find_if(mapped.entries.begin(), mapped.entries.end(),
                                           [&](const TargetTextures::Entry& e) { return e.source == id; });
            if (kept != mapped.entries.end()) {
                next.push_back(*kept);
                mapped.entries.erase(kept);
            } else {
                next.push_back(TargetTextures::Entry{id, textures.CreateTarget(made)});
            }
        }
    }
    // What is left: targets the source let go (or that follow one it let go). Released after the new ones are made, in
    // reverse, so a follower goes before the target it follows.
    for (auto it = mapped.entries.rbegin(); it != mapped.entries.rend(); ++it) textures.Release(it->texture);
    mapped.entries = std::move(next);
}

std::optional<CameraPictureNeed> PictureNeedOf(const std::uint64_t camera, const std::optional<TextureId>& output, const bool hdr,
                                                 const std::uint32_t samples, const bool postProcessed) {
    if (!hdr && samples <= 1 && !postProcessed) return std::nullopt;
    return CameraPictureNeed{camera, output, hdr, samples};
}

const CameraPictures::Picture* CameraPictures::Of(const std::uint64_t camera) const noexcept {
    for (const Picture& p : pictures) {
        if (p.need.camera == camera) return &p;
    }
    return nullptr;
}

CameraPictures::Picture* CameraPictures::Of(const std::uint64_t camera) noexcept {
    return const_cast<Picture*>(std::as_const(*this).Of(camera));
}

std::optional<TextureId> CameraPictures::DepthOf(const std::optional<TextureId>& output, const std::uint32_t samples) const noexcept {
    for (const Depth& d : depths) {
        if (d.output == output && d.samples == samples) return d.depth;
    }
    return std::nullopt;
}

namespace {

// A camera's picture, multisampled picture or depth: its target's size, read between its texels linearly.
RenderTargetDesc FollowingDescOf(const std::optional<TextureId>& output, const RenderTargetFormat format, const std::uint32_t samples) noexcept {
    RenderTargetDesc desc;
    desc.size = FollowTarget{output};
    desc.format = format;
    desc.filter = TextureFilter::Linear;
    desc.samples = samples;
    return desc;
}

RenderTargetFormat PictureFormatOf(const CameraPictureNeed& need) noexcept {
    return need.hdr ? RenderTargetFormat::Rgba16Float : RenderTargetFormat::Rgba8Unorm;
}

} // namespace

RenderTargetDesc PictureDescOf(const CameraPictureNeed& need) noexcept { return FollowingDescOf(need.output, PictureFormatOf(need), 1); }

TextureId TakeSecondPicture(CameraPictures::Picture& picture, RenderTextures& textures) {
    if (!picture.picture.second) picture.picture.second = textures.CreateTarget(PictureDescOf(picture.need));
    picture.secondTaken = true;
    return *picture.picture.second;
}

void SyncCameraPictures(const std::span<const CameraPictureNeed> needs, RenderTextures& textures, CameraPictures& pictures,
                        const std::span<const CameraDepthNeed> depthNeeds) {
    const auto make = [&](const std::optional<TextureId>& output, const RenderTargetFormat format, const std::uint32_t samples) {
        return textures.CreateTarget(FollowingDescOf(output, format, samples));
    };
    std::vector<CameraPictures::Picture> kept;
    std::vector<CameraPictures::Depth> depths;
    const auto keepDepth = [&](const std::optional<TextureId>& output, const std::uint32_t samples) {
        const auto drawsWith = [&](const CameraPictures::Depth& d) { return d.output == output && d.samples == samples; };
        if (std::any_of(depths.begin(), depths.end(), drawsWith)) return;
        const auto keptDepth = std::find_if(pictures.depths.begin(), pictures.depths.end(), drawsWith);
        if (keptDepth != pictures.depths.end()) {
            depths.push_back(*keptDepth);
            pictures.depths.erase(keptDepth);
        } else {
            depths.push_back(CameraPictures::Depth{output, samples, make(output, RenderTargetFormat::Depth, samples)});
        }
    };
    for (const CameraPictureNeed& need : needs) {
        const auto same = std::find_if(pictures.pictures.begin(), pictures.pictures.end(),
                                       [&](const CameraPictures::Picture& p) { return p.need == need; });
        if (same != pictures.pictures.end()) {
            CameraPictures::Picture picture = *same;
            pictures.pictures.erase(same);
            if (picture.picture.second && !picture.secondTaken) {
                textures.Release(*picture.picture.second);
                picture.picture.second.reset();
            }
            picture.secondTaken = false;
            kept.push_back(picture);
        } else {
            const RenderTargetFormat format = PictureFormatOf(need);
            CameraPictures::Picture made{need, CameraPicture{textures.CreateTarget(PictureDescOf(need)), std::nullopt, std::nullopt}};
            if (need.samples > 1) made.picture.multisampled = make(need.output, format, need.samples);
            kept.push_back(made);
        }
        keepDepth(need.output, need.samples);
    }
    for (const CameraDepthNeed& need : depthNeeds) keepDepth(need.output, need.samples);
    for (const CameraPictures::Picture& gone : pictures.pictures) {
        if (gone.picture.second) textures.Release(*gone.picture.second);
        if (gone.picture.multisampled) textures.Release(*gone.picture.multisampled);
        textures.Release(gone.picture.colour);
    }
    for (const CameraPictures::Depth& gone : pictures.depths) textures.Release(gone.depth);
    pictures.pictures = std::move(kept);
    pictures.depths = std::move(depths);
}

} // namespace GYO::Engine::Render
