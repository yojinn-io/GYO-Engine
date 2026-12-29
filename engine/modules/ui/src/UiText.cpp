#include "engine/ui/UiText.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace GYO::Engine::Ui {

namespace {
std::atomic<std::uint64_t> nextId{1};

// Text takes a width in 26.6 fixed point (2^23 pixels at most); no line is as wide as this, so a wider box breaks
// the lines as this one does.
constexpr float kWidestBreakPx = 4194304.0F;

// The layouts kept past the frame they were asked for: a menu page has a hundred or two, a HUD some tens.
constexpr std::size_t kKeptLayouts = 256;
} // namespace

UiText::UiText(Text::AtlasOptions atlas) : id_(nextId.fetch_add(1, std::memory_order_relaxed)), atlas_(atlas) {}

Text::TextResult<void> UiText::AddFont(std::string id, const Text::FontData& data, const std::uint32_t faceIndex) {
    if (fonts_.find(id) != fonts_.end()) return {};
    auto font = context_.AddFont(data, faceIndex);
    if (!font) return Base::Err(std::move(font).error());
    fonts_.emplace(std::move(id), font.value());
    return {};
}

Text::TextResult<void> UiText::AddFallbackFont(std::string id, const Text::FontData& data,
                                               const std::uint32_t faceIndex) {
    auto font = fonts_.find(id);
    if (font == fonts_.end()) {
        auto added = context_.AddFont(data, faceIndex);
        if (!added) return Base::Err(std::move(added).error());
        font = fonts_.emplace(std::move(id), added.value()).first;
    }
    if (std::find(fallbacks_.begin(), fallbacks_.end(), font->second) == fallbacks_.end()) {
        fallbacks_.push_back(font->second);
        ++fallbackRevision_;
    }
    return {};
}

bool UiText::HasFont(const std::string_view id) const {
    return fonts_.find(id) != fonts_.end();
}

const Text::TextLayout* UiText::Layout(const std::string_view fontId, const float sizePx, const std::string_view utf8,
                                       const Text::HorizontalAlign align, const std::optional<float> maxWidth) {
    const auto font = fonts_.find(fontId);
    if (font == fonts_.end()) return nullptr;
    std::optional<float> breakWidth;
    if (maxWidth) breakWidth = std::min(*maxWidth, kWidestBreakPx);
    std::optional<std::uint32_t> maxWidthBits;
    if (breakWidth) maxWidthBits = std::bit_cast<std::uint32_t>(*breakWidth);
    Key key{std::string(fontId), std::bit_cast<std::uint32_t>(sizePx), align, maxWidthBits, std::string(utf8),
            fallbackRevision_};
    if (const auto found = layouts_.find(key); found != layouts_.end()) {
        found->second.used = frame_;
        return &found->second.layout;
    }
    // The layout's own font first, then the fallback order without it.
    std::vector<Text::FontId> fonts;
    fonts.reserve(1 + fallbacks_.size());
    fonts.push_back(font->second);
    for (const Text::FontId fallback : fallbacks_) {
        if (fallback != font->second) fonts.push_back(fallback);
    }
    Text::TextSpan span;
    span.byteBegin = 0;
    span.byteEnd = static_cast<std::uint32_t>(utf8.size());
    span.style.fonts = std::span<const Text::FontId>(fonts);
    span.style.sizePx = sizePx;
    const Text::ShapedText shaped = context_.Shape(utf8, std::span<const Text::TextSpan>(&span, 1));
    Text::LayoutOptions options;
    options.align = align;
    options.maxWidth = breakWidth;
    Entry entry{context_.Layout(shaped, options), frame_};
    const auto [placed, inserted] = layouts_.emplace(std::move(key), std::move(entry));
    (void)inserted;
    return &placed->second.layout;
}

Text::RasterResult UiText::Rasterize(const Text::TextLayout& layout) {
    return context_.Rasterize(layout, atlas_);
}

void UiText::EndFrame() {
    if (layouts_.size() > kKeptLayouts) {
        std::vector<std::map<Key, Entry>::iterator> old;
        for (auto it = layouts_.begin(); it != layouts_.end(); ++it) {
            if (it->second.used != frame_) old.push_back(it);
        }
        const std::size_t excess = std::min(layouts_.size() - kKeptLayouts, old.size());
        const auto last = old.begin() + static_cast<std::ptrdiff_t>(excess);
        std::partial_sort(old.begin(), last, old.end(),
                          [](const auto& a, const auto& b) { return a->second.used < b->second.used; });
        for (auto it = old.begin(); it != last; ++it) layouts_.erase(*it);
    }
    ++frame_;
}

} // namespace GYO::Engine::Ui
