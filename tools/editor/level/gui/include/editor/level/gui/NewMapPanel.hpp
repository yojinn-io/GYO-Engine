#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/NewMap.hpp"

#include <optional>
#include <string>
#include <vector>

// The buttons that change which maps the game has, and what each asks first.
namespace editor::level::gui {

class ChangePanel {
public:
    // How it ended. Why it was not done is said where it was asked for, which opens again if it was closed meanwhile.
    void Refused(Problems why);
    void Done(Phrase what, std::vector<Phrase> notes = {});
    // Something else is asked for by now.
    void Forget() {
        done_.reset();
        notes_.clear();
    }

protected:
    // The button, and whether what it asks is open: then what is asked goes between this and End. isAsking: the last is
    // not done yet.
    [[nodiscard]] bool Begin(const editor::gui::Speech& speech, const char* word, const char* popup, bool isAsking);
    // Whether it is to be done, once.
    [[nodiscard]] bool End(const editor::gui::Speech& speech, const char* word, bool isAsking);
    // Below the button, also while nothing is asked.
    void DrawDone(const editor::gui::Speech& speech);
    // Again, if it was closed meanwhile.
    void Reopen() { opens_ = true; }
    // This frame: its button was pressed; and what it asked for is done.
    [[nodiscard]] bool IsAfresh() const noexcept { return isAfresh_; }
    [[nodiscard]] bool IsDone() const noexcept { return closes_; }

private:
    Problems wrong_;
    std::optional<Phrase> done_; // until the next is asked for
    std::vector<Phrase> notes_;  // with it
    bool isAfresh_ = false;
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
    // The map that is to go, once: the one that was open when its button was pressed, whichever is by now. Empty: none is.
    [[nodiscard]] std::optional<std::string> Draw(const editor::gui::Speech& speech, const std::string& open, bool isAsking);

private:
    std::string map_;
};

} // namespace editor::level::gui
