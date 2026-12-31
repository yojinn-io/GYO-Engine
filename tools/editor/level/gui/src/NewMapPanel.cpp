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
constexpr const char* kPopup = "new_map";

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

std::optional<NewMapRequest> NewMapPanel::Draw(const Gui::Speech& speech, const bool isAsking) {
    std::optional<NewMapRequest> request;
    const bool isPressed = ImGui::Button((speech("new_map.new") + "###new_map").c_str(), {-FLT_MIN, 0});
    if ((std::exchange(opens_, false) || isPressed) && !ImGui::IsPopupOpen(kPopup)) ImGui::OpenPopup(kPopup);
    ImGui::SetNextWindowSizeConstraints({kWidth, 0}, {kWidth, FLT_MAX});
    if (Gui::BeginPopupUnder(kPopup)) {
        ImGui::BeginDisabled(isAsking);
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
        Gui::ColoredWrapped(color::kWarning, speech("maps.no_undo"));
        if (ImGui::Button((speech("new_map.make") + "###make").c_str())) {
            wrong_.clear();
            done_.reset();
            request = asked_;
        }
        ImGui::EndDisabled();
        if (isAsking) Gui::Colored(color::kMuted, speech("maps.asking"));
        DrawWrong(speech, wrong_);
        if (closes_) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    closes_ = false;
    if (done_) Gui::ColoredWrapped(color::kGreen, speech.words.Text(*done_, speech.language));
    return request;
}

void NewMapPanel::Refused(Problems why) {
    wrong_ = std::move(why);
    opens_ = true;
}

void NewMapPanel::Done(Phrase what) {
    done_ = std::move(what);
    asked_ = {};
    wrong_.clear();
    closes_ = true;
}

} // namespace editor::level::gui
