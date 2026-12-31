#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/NewMap.hpp"

#include <optional>

// The button that opens a new map, and what is asked for one.
namespace editor::level::gui {

class NewMapPanel final {
public:
    // The one that is asked for, once. isAsking: the last is not made yet.
    [[nodiscard]] std::optional<NewMapRequest> Draw(const editor::gui::Speech& speech, bool isAsking);

    // How it ended. Why one was not made is said where it was asked for, which opens again if it was closed meanwhile.
    void Refused(Problems why);
    void Done(Phrase what);

private:
    NewMapRequest asked_;
    Problems wrong_;
    std::optional<Phrase> done_; // until the next is asked for
    bool opens_ = false;
    bool closes_ = false;
};

} // namespace editor::level::gui
