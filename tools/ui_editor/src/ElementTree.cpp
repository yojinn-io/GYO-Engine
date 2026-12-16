#include "ElementTree.hpp"

#include <algorithm>

namespace ui_editor::detail {

UiCanvas* FindCanvas(UiDocument& document, const std::string_view id) noexcept {
    const auto found = std::find_if(document.canvases.begin(), document.canvases.end(),
                                    [&](const UiCanvas& canvas) { return canvas.id == id; });
    return found == document.canvases.end() ? nullptr : &*found;
}

const UiCanvas* FindCanvas(const UiDocument& document, const std::string_view id) noexcept {
    return FindCanvas(const_cast<UiDocument&>(document), id);
}

UiElement* FindElement(Elements& elements, const std::string_view id) noexcept {
    for (UiElement& element : elements) {
        if (element.id == id) return &element;
        if (UiElement* found = FindElement(element.children, id)) return found;
    }
    return nullptr;
}

const UiElement* FindElement(const Elements& elements, const std::string_view id) noexcept {
    return FindElement(const_cast<Elements&>(elements), id);
}

Elements* SiblingsOf(Elements& elements, const std::string_view id) noexcept {
    for (UiElement& element : elements) {
        if (element.id == id) return &elements;
        if (Elements* found = SiblingsOf(element.children, id)) return found;
    }
    return nullptr;
}

const UiElement* ParentOf(const Elements& elements, const std::string_view id) noexcept {
    for (const UiElement& element : elements) {
        for (const UiElement& child : element.children) {
            if (child.id == id) return &element;
        }
        if (const UiElement* found = ParentOf(element.children, id)) return found;
    }
    return nullptr;
}

bool Contains(const UiElement& element, const std::string_view id) noexcept {
    if (element.id == id) return true;
    const auto below = [&](const Elements& elements) {
        return std::any_of(elements.begin(), elements.end(), [&](const UiElement& each) { return Contains(each, id); });
    };
    return below(element.itemTemplate) || below(element.children);
}

void CollectIds(const Elements& elements, std::set<std::string, std::less<>>& ids) {
    for (const UiElement& element : elements) {
        ids.insert(element.id);
        CollectIds(element.itemTemplate, ids);
        CollectIds(element.children, ids);
    }
}

} // namespace ui_editor::detail
