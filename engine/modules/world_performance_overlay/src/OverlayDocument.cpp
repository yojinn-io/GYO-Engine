#include "OverlayDocument.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

namespace {

bool Contains(const std::vector<Ui::UiElement>& elements, const std::string_view id) {
    for (const Ui::UiElement& element : elements) {
        if (element.id == id || Contains(element.children, id)) return true;
    }
    return false;
}

} // namespace

Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument() {
    auto parsed = Ui::UiDocumentCodec::Parse(OverlayDocumentText(), "performance_overlay");
    if (!parsed) return Base::Err(std::move(parsed.error()));
    return std::make_shared<const Ui::UiDocument>(std::move(*parsed));
}

std::unordered_set<std::string> DeclaredBindings(const Ui::UiDocument& document) {
    std::unordered_set<std::string> ids;
    for (const Ui::UiBindingDeclaration& binding : document.bindings) ids.insert(binding.id);
    return ids;
}

bool HasElement(const Ui::UiDocument& document, const std::string_view id) {
    for (const Ui::UiCanvas& canvas : document.canvases) {
        if (canvas.id == PerformanceOverlay::kCanvas) return Contains(canvas.children, id);
    }
    return false;
}

PerformanceOverlay::GraphColours GraphColoursOf(const Ui::UiDocument& document, std::vector<std::string>& missing) {
    const auto colour = [&](const char* name) {
        const auto found = document.colors.find(name);
        if (found == document.colors.end()) {
            missing.emplace_back(name);
            return Math::Vec4{};
        }
        const Ui::UiColor& c = found->second;
        return Math::Vec4{c.red, c.green, c.blue, c.alpha};
    };
    PerformanceOverlay::GraphColours colours;
    colours.good = colour(PerformanceOverlay::kGraphColours[0]);
    colours.warn = colour(PerformanceOverlay::kGraphColours[1]);
    colours.bad = colour(PerformanceOverlay::kGraphColours[2]);
    colours.target = colour(PerformanceOverlay::kGraphColours[3]);
    return colours;
}

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
