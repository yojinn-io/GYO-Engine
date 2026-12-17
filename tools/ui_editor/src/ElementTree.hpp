#pragma once

#include "ui_editor/UiSource.hpp"

#include <set>
#include <string>
#include <string_view>
#include <vector>

// Finding elements in a document's tree by id, for the Editor's structural edits. An element is found through
// children only: a list's template is edited with its list (Editor::SetElement), as master's hierarchy did. Not part of
// the public include directory.
namespace ui_editor::detail {

using Elements = std::vector<UiElement>;

[[nodiscard]] UiCanvas* FindCanvas(UiDocument& document, std::string_view id) noexcept;
[[nodiscard]] const UiCanvas* FindCanvas(const UiDocument& document, std::string_view id) noexcept;

// The element of id in elements or below them, through children; null when there is none.
[[nodiscard]] UiElement* FindElement(Elements& elements, std::string_view id) noexcept;
[[nodiscard]] const UiElement* FindElement(const Elements& elements, std::string_view id) noexcept;

// The list that holds the element of id: elements, or the children of an element below them; null when none does.
[[nodiscard]] Elements* SiblingsOf(Elements& elements, std::string_view id) noexcept;

// The element whose child the element of id is, through children; null when it is one of elements, or is not there.
[[nodiscard]] const UiElement* ParentOf(const Elements& elements, std::string_view id) noexcept;

// Whether element, or an element below it (its template and children), has id.
[[nodiscard]] bool Contains(const UiElement& element, std::string_view id) noexcept;

// Every element id of elements and below them, their templates included (what the codec keeps unique in a canvas).
void CollectIds(const Elements& elements, std::set<std::string, std::less<>>& ids);

} // namespace ui_editor::detail
