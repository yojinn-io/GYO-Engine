#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/NewMap.hpp"

#include <optional>
#include <string>

// The buttons that change which maps the game has, and what each asks first.
namespace editor::level::gui {

class ChangePanel {
public:
    // How it ended. Why it was not done is said where it was asked for, which opens again if it was closed meanwhile.
    void Refused(Problems why);
    void Done(Phrase what);
    // Something else is asked for by now.
    void Forget() { done_.reset(); }

protected:
    // The button, and whether what it asks is open: then what is asked goes between this and End. isAsking: the last is
    // not done yet.
    [[nodiscard]] bool Begin(const editor::gui::Speech& speech, const char* word, const char* popup, bool isAsking);
    // Whether it is to be done, once.
    [[nodiscard]] bool End(const editor::gui::Speech& speech, const char* word, bool isAsking);
    // Below the button, also while nothing is asked.
    void DrawDone(const editor::gui::Speech& speech);
    [[nodiscard]] bool HasDone() const noexcept { return done_.has_value(); }

private:
    Problems wrong_;
    std::optional<Phrase> done_; // until the next is asked for
    bool opens_ = false;
    bool closes_ = false;
};

class NewMapPanel final : public ChangePanel {
public:
    // The one that is asked for, once.
    [[nodiscard]] std::optional<NewMapRequest> Draw(const editor::gui::Speech& speech, bool isAsking);

private:
    NewMapRequest asked_;
};

class RemoveMapPanel final : public ChangePanel {
public:
    // Whether the map is to go, once. Empty: none is shown.
    [[nodiscard]] bool Draw(const editor::gui::Speech& speech, const std::string& map, bool isAsking);
};

} // namespace editor::level::gui
