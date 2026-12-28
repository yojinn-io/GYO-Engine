#include "editor/data/gui/DataWindow.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/shell/ObjectText.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <utility>

namespace editor::data::gui {

namespace Base = GYO::Engine::Base;
namespace Gui = editor::gui;
namespace Json = GYO::Engine::Json;
namespace color = editor::gui::color;

namespace {

// How long nothing changes before the game is asked, in seconds.
constexpr float kStill = 1.0F;

const std::string& IdOf(const Entry& entry) { return entry.id.empty() ? entry.name : entry.id; }

bool Contains(const std::string& text, const std::string& part) {
    const auto lower = [](const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return part.empty() || !std::ranges::search(text, part, {}, lower, lower).empty();
}

} // namespace

DataWindow::DataWindow(std::shared_ptr<const Project> project, Workspace workspace)
    : session_{Documents::Open(std::move(project), std::move(workspace)), {}} {
    const std::vector<RecordKind>& kinds = Document().All().Kinds().records;
    GYO_ASSERT(!kinds.empty()); // without one there is no such workspace
    visited_.push_back({kinds.front().name, kinds.front().index});
}

// ---- what follows from a change

void DataWindow::Changed() {
    ++step_;
    still_ = 0;
    hears_ = false; // an answer on its way is about what was
    isNew_ = true;
    saved_.reset();
    notSaved_.clear();
    saysDraftsLeft_ = false;
}

void DataWindow::Update(const float seconds) {
    still_ += seconds;
    if (!std::exchange(isNew_, false)) return;
    own_ = Document().Check();
    problems_ = Together(own_, games_);
    notInFile_.clear();
    for (const Candidate& one : Document().Changed()) notInFile_.emplace(one.path, KeptIn::Draft);
    for (const std::string& path : Document().Unkept()) notInFile_.insert_or_assign(path, KeptIn::Nowhere);
    kept_ = KeptIn::File;
    for (const auto& [path, where] : notInFile_) kept_ = std::max(kept_, where);
}

// ---- the game's answers and the saves

bool DataWindow::WantsCheck() const noexcept { return still_ >= kStill && asked_ != step_; }

std::vector<Candidate> DataWindow::Asked() {
    asked_ = step_;
    hears_ = true;
    return Document().Changed();
}

void DataWindow::Hear(const Result<CheckAnswer>& answer) {
    if (!std::exchange(hears_, false)) return;
    isNew_ = true;
    games_.clear();
    unheard_.reset();
    if (!answer) {
        unheard_ = Phrase{answer.error().code == ErrorCode::NotBuilt ? "check.not_built" : "check.no_answer", {}};
        return;
    }
    games_ = answer->problems;
    for (const CheckAnswer::Unread& one : answer->unread) {
        if (!Has(one.path) || one.because.empty()) continue;
        games_.push_back({.severity = Severity::Warning, .path = one.path, .message = Phrase{"batch.not_reached", {{"file", one.because}}}});
    }
}

Savable& DataWindow::SaveBegins() {
    saving_ = step_;
    saved_.reset();
    notSaved_.clear();
    return session_.documents;
}

void DataWindow::NotSaved(const Error& error) {
    notSaved_ = Base::Describe(error);
    isNew_ = true;
}

void DataWindow::Saved(const PendingSave::Outcomes& outcomes) {
    isNew_ = true;
    const auto isLeftOut = [](const auto& one) { return !one.second || one.second->state != SaveState::Saved; };
    // Changes made since are not saved, though those before are.
    if (step_ == saving_ || std::ranges::any_of(outcomes, isLeftOut)) saved_ = outcomes;
    if (std::ranges::none_of(outcomes, [&](const auto& one) { return Has(one.first); })) return;
    // The game was asked without the files that were left out, each time others: what it says of all of them is another question.
    hears_ = false;
    AskAgain();
}

// ---- what is looked at

const RecordKind* DataWindow::IndexOf(const std::string_view path) const {
    const auto& kinds = Document().All().Kinds().records;
    const auto kind = std::ranges::find(kinds, path, &RecordKind::index);
    return kind != kinds.end() ? &*kind : nullptr;
}

bool DataWindow::Has(const std::string_view path) const { return IndexOf(path) != nullptr || Document().All().EntryAt(path) != nullptr; }

bool DataWindow::GoTo(const std::string_view path) {
    const Entry* const entry = Document().All().EntryAt(path);
    const RecordKind* const kind = entry != nullptr ? entry->kind : IndexOf(path);
    if (kind == nullptr) return false;
    reveal_ = true;
    if (Place() == path) return true;
    visited_.resize(at_ + 1);
    visited_.push_back({kind->name, std::string(path)});
    ++at_;
    return true;
}

const std::string& DataWindow::Place() const { return Shown() != nullptr ? visited_[at_].path : ShownKind().index; }

std::optional<std::size_t> DataWindow::Next(const std::size_t step) const {
    for (std::size_t at = at_ + step; at < visited_.size(); at += step) {
        if (Has(visited_[at].path) && visited_[at].path != Place()) return at;
    }
    return std::nullopt;
}

void DataWindow::Step(const std::size_t step) {
    if (const auto at = Next(step)) at_ = *at;
    reveal_ = true;
}

std::string DataWindow::UndoneIn() const {
    const std::string& place = Place();
    if (Document().CanUndo(place)) return place;
    const std::string& index = ShownKind().index;
    const auto copies = copies_.find(index);
    const bool isLast = copies != copies_.end() && copies->second.made > 0 && copies->second.paths[copies->second.made - 1] == place;
    return isLast && Document().CanUndo(index) ? index : std::string();
}

std::string DataWindow::RedoneIn() const { return Document().CanRedo(Place()) ? Place() : std::string(); }

void DataWindow::Undo() {
    const std::string path = UndoneIn();
    if (path.empty() || !session_.documents.Undo(path)) return;
    if (const auto copies = copies_.find(path); copies != copies_.end()) --copies->second.made;
    Changed();
}

void DataWindow::Redo() {
    const std::string path = RedoneIn();
    if (path.empty() || !session_.documents.Redo(path)) return;
    if (const auto copies = copies_.find(path); copies != copies_.end()) ++copies->second.made;
    Changed();
}

bool DataWindow::Copy(const Entry& entry) {
    const std::string index = entry.kind->index;
    const auto text = GYO::Engine::Shell::ObjectText([&](Json::Writer& writer) {
        writer.Key(arg::kKind);
        writer.String(entry.kind->name);
        writer.Key(arg::kRecord);
        writer.String(IdOf(entry));
        writer.Key(arg::kNewId);
        writer.String(newId_);
    });
    // What is typed may be no text at all.
    const auto called = text ? Operations().CallText(session_, op::kCopy, *text) : Operations().CallText(session_, op::kCopy, "{}");
    if (!called || !*called) {
        notCopied_ = called ? Base::Describe(called->error()) : Base::Describe(called.error());
        return false;
    }
    Changed();
    Copies& copies = copies_[index];
    copies.paths.resize(copies.made);
    copies.paths.push_back(session_.changed);
    ++copies.made;
    return GoTo(session_.changed);
}

// ---- the list

const char* DataWindow::StateOf(const std::string& path) const {
    const auto where = notInFile_.find(path);
    return where == notInFile_.end() ? nullptr : where->second == KeptIn::Nowhere ? "window.unsaved" : "data.draft";
}

bool DataWindow::IsFound(const Entry& entry) const {
    return Contains(Document().All().TitleOf(entry), filter_) || Contains(IdOf(entry), filter_);
}

void DataWindow::DrawList(const Gui::Speech& speech) {
    Gui::Icon("search", ImGui::GetFrameHeight());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", speech("data.filter").c_str(), &filter_);
    const Records& all = Document().All();
    const std::string place = Place();
    const Entry* const shown = Shown();
    std::string wanted;
    for (const RecordKind& kind : all.Kinds().records) {
        std::vector<const Entry*> listed;
        if (const auto* const entries = all.Of(kind.name)) {
            for (const Entry& entry : *entries) {
                if (IsFound(entry)) listed.push_back(&entry);
            }
        }
        if (!filter_.empty() && listed.empty()) continue;
        if (!filter_.empty() || (reveal_ && shown != nullptr && shown->kind == &kind)) ImGui::SetNextItemOpen(true);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        // Its arrow opens it, its name shows its page.
        const ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow |
                                         (place == kind.index ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None);
        const bool open = ImGui::TreeNodeEx((speech(kind.label) + "###" + kind.name).c_str(), flags);
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) wanted = kind.index;
        const std::string count = std::to_string(listed.size());
        ImGui::SameLine(right - ImGui::CalcTextSize(count.c_str()).x);
        Gui::Colored(color::kMuted, count);
        if (!open) continue;
        for (const Entry* const entry : listed) {
            const std::string title = all.TitleOf(*entry);
            if (ImGui::Selectable((title + "###" + entry->path).c_str(), entry->path == place)) wanted = entry->path;
            if (reveal_ && entry->path == place) ImGui::SetScrollHereY();
            if (title != IdOf(*entry)) {
                ImGui::SameLine();
                Gui::Colored(color::kMuted, IdOf(*entry));
            }
            if (const char* const state = StateOf(entry->path)) {
                ImGui::SameLine();
                Gui::Colored(color::kWarning, speech(state));
            }
        }
        ImGui::TreePop();
    }
    reveal_ = false;
    if (wanted.empty()) return;
    GoTo(wanted);
    reveal_ = false; // it is under the mouse
}

// ---- the page

void DataWindow::DrawPage(const Gui::Speech& speech) {
    DrawNotice(speech);
    if (const Entry* const entry = Shown()) DrawRecord(speech, *entry);
    else DrawKind(speech, ShownKind());
}

void DataWindow::DrawNotice(const Gui::Speech& speech) {
    const bool saysLeft = saysDraftsLeft_ && !Document().DraftsLeft().empty();
    if (!saved_ && notSaved_.empty() && !saysLeft) return;
    if (!notSaved_.empty()) {
        Gui::ColoredWrapped(color::kError, speech("save.failed"));
        Gui::ColoredWrapped(color::kMuted, notSaved_);
    }
    if (saysLeft) {
        for (const Problem& one : Document().DraftsLeft()) Gui::ColoredWrapped(color::kWarning, one.Message(speech.words, speech.language));
    }
    if (saved_) {
        if (std::ranges::all_of(*saved_, [](const auto& one) { return one.second && one.second->state == SaveState::Saved; })) {
            Gui::Colored(color::kGreen, speech("save.done"));
        }
        Gui::DrawLeftOut(speech, *saved_);
    }
    ImGui::Separator();
}

void DataWindow::DrawRecord(const Gui::Speech& speech, const Entry& entry) {
    Gui::Title(Document().All().TitleOf(entry));
    Gui::ColoredWrapped(color::kMuted, speech(entry.kind->label) + "  " + IdOf(entry) + "  " + entry.path);
    if (const char* const state = StateOf(entry.path)) Gui::Colored(color::kWarning, speech(state));
    if (!entry.kind->newFile.empty() && entry.content && DrawCopy(speech, entry)) return;
    for (const Problem& problem : problems_) {
        if (problem.path != entry.path) continue;
        Gui::ColoredWrapped(Gui::ColorOf(problem.severity), (problem.member.empty() ? "" : problem.member + "  ") + problem.Message(speech.words, speech.language));
    }
}

bool DataWindow::DrawCopy(const Gui::Speech& speech, const Entry& entry) {
    if (ImGui::Button((speech("data.copy") + "###copy").c_str())) {
        newId_ = IdOf(entry);
        notCopied_.clear();
        ImGui::OpenPopup("copy");
    }
    if (!ImGui::BeginPopup("copy")) return false;
    Gui::Colored(color::kMuted, speech("data.new_id"));
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const bool entered = ImGui::InputText("##new_id", &newId_, ImGuiInputTextFlags_EnterReturnsTrue);
    if (!notCopied_.empty()) {
        Gui::Colored(color::kError, speech("data.cannot_copy"));
        Gui::Colored(color::kMuted, notCopied_);
    }
    const bool isMade = (ImGui::Button((speech("data.copy_now") + "###copy_now").c_str()) || entered) && Copy(entry);
    if (isMade) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return isMade;
}

void DataWindow::DrawKind(const Gui::Speech& speech, const RecordKind& kind) {
    Gui::Title(speech(kind.label));
    Gui::ColoredWrapped(color::kMuted, kind.index);
    const Records& all = Document().All();
    const auto* const entries = all.Of(kind.name);
    std::string wanted;
    if (entries != nullptr && ImGui::BeginTable("records", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        for (const Entry& entry : *entries) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable((all.TitleOf(entry) + "###" + entry.path).c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) wanted = entry.path;
            ImGui::TableNextColumn();
            Gui::Colored(color::kMuted, IdOf(entry));
            ImGui::TableNextColumn();
            if (const char* const state = StateOf(entry.path)) Gui::Colored(color::kWarning, speech(state));
        }
        ImGui::EndTable();
    }
    for (const Problem& problem : problems_) {
        if (problem.path == kind.index) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    if (!wanted.empty()) GoTo(wanted);
}

const Problem* DataWindow::DrawProblems(const Gui::Speech& speech, const bool saysWhyNot) const {
    if (saysWhyNot && unheard_) Gui::ColoredWrapped(color::kWarning, speech(unheard_->word, unheard_->values));
    const Problem* clicked = nullptr;
    for (std::size_t i = 0; i < problems_.size(); ++i) {
        const Problem& problem = problems_[i];
        const Entry* const entry = Document().All().EntryAt(problem.path);
        std::string line = entry != nullptr ? speech(entry->kind->label) + " " + Document().All().TitleOf(*entry) : problem.path;
        if (problem.object) line += " " + std::to_string(*problem.object);
        if (!problem.member.empty()) line += "  " + problem.member;
        line += "  " + problem.Message(speech.words, speech.language);
        ImGui::PushStyleColor(ImGuiCol_Text, Gui::ColorOf(problem.severity));
        if (ImGui::Selectable((line + "###data" + std::to_string(i)).c_str())) clicked = &problem;
        ImGui::PopStyleColor();
        if (!problem.detail.empty()) ImGui::SetItemTooltip("%s", problem.detail.c_str());
    }
    return clicked;
}

std::vector<Gui::Hint> DataWindow::Hints(const Gui::Speech& speech) {
    return {{speech("hint.data_kind"), speech("hint.data_all")}, {speech("hint.data_record"), speech("hint.data_one")},
            {std::string(Gui::kCommandKey) + " Z", speech("window.undo")}};
}

} // namespace editor::data::gui
