#include "editor/level/gui/NewMapPanel.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <cfloat>
#include <cstdint>
#include <string>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace color = editor::gui::color;

constexpr float kWidth = 420;

void DrawWrong(const Gui::Speech& speech, const Problems& problems) {
    for (const Problem& problem : problems) {
        Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        std::string where = problem.path;
        for (const std::string* const more : {&problem.member, &problem.detail}) {
            if (!more->empty()) where += (where.empty() ? "" : "\n") + *more;
        }
        if (!where.empty()) Gui::ColoredWrapped(color::kMuted, where);
    }
}

} // namespace

bool ChangePanel::Begin(const Gui::Speech& speech, const char* const word, const char* const popup, const bool isAsking) {
    const bool isPressed = ImGui::Button((speech(word) + "###" + popup).c_str(), {-FLT_MIN, 0});
    isAfresh_ = isPressed && !ImGui::IsPopupOpen(popup);
    if (isAfresh_) wrong_.clear();
    if ((std::exchange(opens_, false) || isPressed) && !ImGui::IsPopupOpen(popup)) ImGui::OpenPopup(popup);
    ImGui::SetNextWindowSizeConstraints({kWidth, 0}, {kWidth, FLT_MAX});
    if (!Gui::BeginPopupUnder(popup)) return false;
    ImGui::BeginDisabled(isAsking);
    return true;
}

bool ChangePanel::End(const Gui::Speech& speech, const char* const word, const bool isAsking) {
    Gui::ColoredWrapped(color::kWarning, speech("maps.no_undo"));
    const bool isWanted = ImGui::Button((speech(word) + "###now").c_str());
    if (isWanted) {
        wrong_.clear();
        Forget();
    }
    ImGui::EndDisabled();
    if (isAsking) Gui::Colored(color::kMuted, speech("maps.asking"));
    DrawWrong(speech, wrong_);
    if (closes_) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return isWanted;
}

void ChangePanel::DrawDone(const Gui::Speech& speech) {
    closes_ = false;
    if (done_) Gui::ColoredWrapped(color::kGreen, speech.words.Text(*done_, speech.language));
    for (const Phrase& note : notes_) Gui::ColoredWrapped(color::kWarning, speech.words.Text(note, speech.language));
}

void ChangePanel::Refused(Problems why) {
    wrong_ = std::move(why);
    opens_ = true;
}

void ChangePanel::Done(Phrase what, std::vector<Phrase> notes) {
    done_ = std::move(what);
    notes_ = std::move(notes);
    wrong_.clear();
    closes_ = true;
}

std::optional<NewMapRequest> NewMapPanel::Draw(const Gui::Speech& speech, const bool isAsking) {
    std::optional<NewMapRequest> request;
    if (Begin(speech, "new_map.new", "new_map", isAsking)) {
        const auto field = [&](const char* const word, const auto& draw) {
            Gui::Colored(color::kMuted, speech(word));
            ImGui::SetNextItemWidth(-FLT_MIN);
            draw();
        };
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        field("new_map.id", [&] { ImGui::InputText("##id", &asked_.id); });
        field("new_map.name", [&] { ImGui::InputText("##name", &asked_.name); });
        constexpr std::uint32_t kStep = 1;
        field("new_map.width", [&] { ImGui::InputScalar("##width", ImGuiDataType_U32, &asked_.width, &kStep); });
        field("new_map.depth", [&] { ImGui::InputScalar("##depth", ImGuiDataType_U32, &asked_.depth, &kStep); });
        if (End(speech, "new_map.make", isAsking)) request = asked_;
    }
    if (IsDone()) asked_ = {}; // the next one, not that again
    DrawDone(speech);
    return request;
}

std::optional<std::string> RemoveMapPanel::Draw(const Gui::Speech& speech, const std::string& open, const bool isAsking) {
    std::optional<std::string> gone;
    ImGui::BeginDisabled(open.empty());
    const bool isShown = Begin(speech, "remove_map.remove", "remove_map", isAsking);
    if (IsAfresh()) map_ = open;
    if (isShown) {
        ImGui::TextUnformatted(speech("remove_map.asks", {{"map", map_}}).c_str());
        Gui::ColoredWrapped(color::kMuted, speech("remove_map.moves"));
        if (End(speech, "remove_map.now", isAsking)) gone = map_;
    }
    ImGui::EndDisabled();
    DrawDone(speech);
    return gone;
}

} // namespace editor::level::gui
