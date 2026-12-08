#include "OverlayDocument.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

namespace {

using namespace PerformanceOverlay;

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

std::set<std::string, std::less<>> LineFields(const Ui::UiDocument& document) {
    for (const Ui::UiBindingDeclaration& binding : document.bindings) {
        if (binding.id != kLinesBinding) continue;
        std::set<std::string, std::less<>> fields;
        for (const char* field : {kLabelField, kValueField}) {
            if (binding.itemFields.contains(field)) fields.emplace(field);
        }
        return fields;
    }
    return {kLabelField, kValueField};
}

bool HasElement(const Ui::UiDocument& document, const std::string_view id) {
    for (const Ui::UiCanvas& canvas : document.canvases) {
        if (canvas.id == kCanvas) return Contains(canvas.children, id);
    }
    return false;
}

GraphColoursRead GraphColoursOf(const Ui::UiDocument& document) {
    std::vector<std::string> missing;
    const auto colour = [&](const char* name) {
        const auto found = document.colors.find(name);
        if (found == document.colors.end()) {
            missing.emplace_back(name);
            return Math::Vec4{};
        }
        const Ui::UiColor& c = found->second;
        return Math::Vec4{c.red, c.green, c.blue, c.alpha};
    };
    const GraphColours colours{.good = colour(kGraphGoodColour), .warn = colour(kGraphWarnColour), .bad = colour(kGraphBadColour),
                               .target = colour(kGraphTargetColour)};
    return {colours, std::move(missing)};
}

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
