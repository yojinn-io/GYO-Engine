#include "editor/data/gui/DataWindow.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/shell/ObjectText.hpp"

#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace editor::data::gui {

namespace Base = GYO::Engine::Base;
namespace Gui = editor::gui;
namespace Json = GYO::Engine::Json;
namespace color = editor::gui::color;

namespace {

// How long nothing changes before the game is asked, in seconds.
constexpr float kStill = 1.0F;

// "pools[0].entries[2]": the list, and which one in it.
std::pair<std::string, std::size_t> ListAndRow(const std::string& member) {
    const std::size_t at = member.rfind('[');
    return {member.substr(0, at), std::stoul(member.substr(at + 1))};
}

bool HasChances(const std::vector<Field>& fields) {
    return std::ranges::any_of(fields, [](const Field& field) { return !field.chances.empty() || HasChances(field.fields); });
}

// Whether one of the fields, at any depth, can name a record of that kind.
bool Names(const std::vector<Field>& fields, const std::string& kind) {
    return std::ranges::any_of(fields, [&](const Field& field) {
        return field.list == kind || Names(field.fields, kind) || std::ranges::any_of(field.cases, [&](const Case& one) { return Names(one.fields, kind); });
    });
}

} // namespace

DataWindow::DataWindow(std::shared_ptr<const Project> project, Workspace workspace)
    : session_{Documents::Open(std::move(project), std::move(workspace)), {}} {
    const std::vector<RecordKind>& kinds = Document().All().Kinds().records;
    GYO_ASSERT(!kinds.empty()); // without one there is nothing to read
    const auto first = std::ranges::find_if(kinds, &RecordKind::hasPage);
    const RecordKind& shown = first != kinds.end() ? *first : kinds.front(); // which is not shown without a page
    visited_.push_back({shown.name, shown.Page()});
}

// ---- what follows from a change

void DataWindow::Changed() {
    ++step_;
    still_ = 0;
    hears_ = false; // an answer on its way is about what was
    isNew_ = true;
    saved_.reset();
    notSaved_.clear();
    notChanged_.clear();
    notHeard_.clear();
    refused_.reset();
}

void DataWindow::Update(const float seconds) {
    // Its row may be gone from the window before it said that it has ended.
    if (!ImGui::IsAnyItemActive()) EndEdit();
    // A value that is dragged; a text takes its own back.
    if (!editing_.empty() && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::ClearActiveID();
    still_ += seconds;
    if (!std::exchange(isNew_, false)) return;
    own_ = Document().Check();
    std::ranges::copy(Document().DraftsLeft(), std::back_inserter(own_));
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
    games_.insert(games_.end(), answer->warnings.begin(), answer->warnings.end());
    for (const CheckAnswer::Unread& one : answer->unread) {
        if (!Has(one.path) || one.because.empty()) continue;
        games_.push_back({.severity = Severity::Warning, .path = one.path, .message = Phrase{"batch.not_reached", {{"file", one.because}}}});
    }
}

Savable& DataWindow::SaveBegins() {
    EndEdit(); // what is typed so far is saved as well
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
    const auto kind = std::ranges::find_if(kinds, [&](const RecordKind& one) { return !one.IsOneFile() && one.index == path; });
    return kind != kinds.end() ? &*kind : nullptr;
}

bool DataWindow::Has(const std::string_view path) const { return IndexOf(path) != nullptr || Document().All().EntryAt(path) != nullptr; }

bool DataWindow::MayLead(const std::string_view path) const {
    const Entry* const entry = Document().All().EntryAt(path);
    const RecordKind* const kind = entry != nullptr ? entry->kind : IndexOf(path);
    return kind == nullptr || kind->hasPage;
}

bool DataWindow::GoTo(const std::string_view path, std::string member) {
    const Entry* const entry = Document().All().EntryAt(path);
    const RecordKind* const kind = entry != nullptr ? entry->kind : IndexOf(path);
    if (kind == nullptr || !MayLead(path)) return false;
    reveal_ = true;
    revealField_ = std::move(member);
    if (Place() == path) return true;
    visited_.resize(at_ + 1);
    visited_.push_back({kind->name, std::string(path)});
    ++at_;
    return true;
}

const std::string& DataWindow::Place() const { return Shown() != nullptr ? visited_[at_].path : ShownKind().Page(); }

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
    if (Shown() != nullptr && Document().CanUndo(place)) return place;
    const std::string& index = ShownKind().index;
    if (place != index) return Document().LastIn(index) == place ? index : std::string();
    const auto done = pageSteps_.find(index);
    if (done == pageSteps_.end()) return {};
    const auto last = std::ranges::find_if(done->second.rbegin(), done->second.rend(), [&](const PageStep& one) { return Document().StepOf(one.path) == one.step; });
    return last != done->second.rend() ? last->path : std::string();
}

std::string DataWindow::RedoneIn() const {
    if (Place() != ShownKind().index) return Document().CanRedo(Place()) ? Place() : std::string();
    const auto done = pageSteps_.find(Place());
    if (done == pageSteps_.end()) return {};
    const auto first = std::ranges::find_if(done->second, [&](const PageStep& one) { return Document().NextStepOf(one.path) == one.step; });
    return first != done->second.end() ? first->path : std::string();
}

void DataWindow::DoneOnPage(const std::string& index, const std::string& path) {
    std::vector<PageStep>& done = pageSteps_[index];
    // What was taken back is not brought again after another step, whichever file's it is.
    std::erase_if(done, [&](const PageStep& one) { return Document().StepOf(one.path) < one.step; });
    done.push_back({path, Document().StepOf(path)});
}

void DataWindow::Undo() {
    EndEdit();
    UndoIn(UndoneIn());
}

void DataWindow::Redo() {
    EndEdit();
    RedoIn(RedoneIn());
}

bool DataWindow::UndoIn(const std::string& path) {
    EndEdit();
    if (!session_.documents.Undo(path)) return false;
    Changed();
    return true;
}

bool DataWindow::RedoIn(const std::string& path) {
    EndEdit();
    if (!session_.documents.Redo(path)) return false;
    Changed();
    return true;
}

// ---- changing it

Result<void> DataWindow::Change(const std::string& path, const std::function<Result<void>(Documents& documents)>& change) {
    EndEdit();
    Documents& documents = session_.documents;
    if (auto begun = documents.BeginDrag(path); !begun) return begun;
    auto done = change(documents);
    if (done) documents.EndDrag();
    else documents.CancelDrag();
    Changed();
    return done;
}

std::string DataWindow::Do(const std::string_view operation, const Entry& entry, const std::function<void(Json::Writer&)>& arguments) {
    const auto text = GYO::Engine::Shell::ObjectText([&](Json::Writer& writer) {
        writer.Key(arg::kKind);
        writer.String(entry.kind->name);
        writer.Key(arg::kRecord);
        writer.String(entry.name); // two may have one id
        arguments(writer);
    });
    if (!text) return Base::Describe(text.error()); // what is typed may be no text at all
    const auto called = Operations().CallText(session_, operation, *text);
    if (!called) return Base::Describe(called.error());
    if (!*called) return Base::Describe(called->error());
    Changed();
    return {};
}

std::string DataWindow::Do(const Entry& entry, const Gui::FieldEdits::Edit& edit) {
    using Act = Gui::FieldEdits::Act;
    const std::string_view member = edit.member;
    const std::string& value = *edit.values.front();
    switch (edit.act) {
    case Act::Set:
        return Do(op::kSet, entry, [&](Json::Writer& writer) {
            writer.Key(arg::kField);
            writer.String(member);
            writer.Key(arg::kValue);
            writer.String(value);
        });
    case Act::AddRow:
        return Do(op::kAddRow, entry, [&](Json::Writer& writer) {
            writer.Key(arg::kList);
            writer.String(ListAndRow(edit.member).first);
            writer.Key(arg::kValue);
            writer.String(value);
        });
    case Act::RemoveRow:
        return Do(op::kRemoveRow, entry, [&](Json::Writer& writer) {
            writer.Key(arg::kRow);
            writer.String(member);
        });
    case Act::SetChance:
        return Do(op::kSetChance, entry, [&](Json::Writer& writer) {
            writer.Key(arg::kRow);
            writer.String(member);
            writer.Key(arg::kChance);
            writer.Double(std::strtod(value.c_str(), nullptr));
            if (!edit.payer) return;
            writer.Key(arg::kPayer);
            writer.Uint(*edit.payer);
        });
    }
    return {};
}

void DataWindow::EndEdit() {
    const std::string path = std::exchange(editing_, {});
    if (path.empty()) return;
    const std::uint64_t before = Document().StepOf(path);
    session_.documents.EndDrag();
    isNew_ = true;
    const std::uint64_t step = Document().StepOf(path);
    if (step == before) return;
    if (chance_ && chance_->path == path) chance_->step = step;
    if (IndexOf(editingAt_) != nullptr) DoneOnPage(editingAt_, path);
}

void DataWindow::GiveUpEdit() {
    refused_.reset();
    if (std::exchange(editing_, {}).empty()) return;
    session_.documents.CancelDrag();
    Changed();
}

void DataWindow::Apply(const Entry entry, const Gui::FieldEdits& edits, std::string place) {
    if (editing_ != entry.path) EndEdit();
    if (edits.isGivenUp) return GiveUpEdit();
    if (edits.made.size() == 1 && edits.made.front().payer) return HavePay(entry, edits.made.front());
    // All that follows from one click, and all of one typing, is one step.
    const bool begins = !edits.made.empty() && editing_.empty();
    if (begins) {
        chance_.reset();
        if (edits.made.front().act == Gui::FieldEdits::Act::SetChance) {
            const auto [list, row] = ListAndRow(edits.made.front().member);
            const auto before = Document().ChancesOf(entry.path, list);
            if (before) chance_ = Chance{entry.path, 0, {list, row, *before}};
        }
        if (const auto begun = session_.documents.BeginDrag(entry.path); !begun) {
            notChanged_ = Base::Describe(begun.error());
            return;
        }
        editing_ = entry.path;
        editingAt_ = std::move(place);
    }
    for (const Gui::FieldEdits::Edit& edit : edits.made) {
        std::string why = Do(entry, edit);
        if (why.empty()) continue;
        if (edit.act == Gui::FieldEdits::Act::SetChance) {
            // What was typed on the way to it was not meant.
            GiveUpEdit();
            chance_.reset();
            refused_ = {edit.member, std::strtod(edit.values.front()->c_str(), nullptr)};
            return;
        }
        if (begins) GiveUpEdit(); // all of it or nothing
        notChanged_ = std::move(why);
        break;
    }
    if (!edits.goesOn || edits.hasEnded) EndEdit();
}

void DataWindow::HavePay(const Entry& entry, const Gui::FieldEdits::Edit& edit) {
    EndEdit();
    if (!session_.documents.Undo(entry.path)) return;
    std::string why = Do(entry, edit);
    if (why.empty()) return;
    session_.documents.Redo(entry.path);
    Changed();
    notChanged_ = std::move(why);
}

Gui::Referred DataWindow::Referred() const {
    return {Document().All().At(), [&all = Document().All()](const std::string& list, const bool byFile, const std::string_view value) {
                const Entry* const entry = all.Find(list, value, byFile);
                return entry != nullptr ? all.TitleOf(*entry) : std::string();
            }};
}

std::function<bool(const std::string& list)> DataWindow::Goes() const {
    return [this](const std::string& list) {
        const RecordKind* const kind = Document().All().Kinds().FindRecord(list);
        return kind != nullptr && kind->hasPage;
    };
}

std::function<std::string(std::string_view member, const Field& field)> DataWindow::NotHeardIn(const Entry& entry) const {
    return [this, &entry](const std::string_view member, const Field& field) {
        if (!canListen_) return std::string("data.no_sound_device");
        return ListenTo(Document().All(), entry, field, member).silent;
    };
}

std::string DataWindow::AskedIn(const Entry& entry, const Gui::FieldEdits& edits) {
    if (edits.listensTo) {
        const Field& field = *FindField(entry.kind->fields, entry.content->Root(), *edits.listensTo);
        notHeard_.clear();
        sound_ = Sound{std::string(*FindValue(entry.content->Root(), *edits.listensTo)->AsString()),
                       ListenTo(Document().All(), entry, field, *edits.listensTo).gain};
    }
    const Entry* const named = edits.goesTo ? Document().All().Find(edits.goesTo->list, edits.goesTo->value, edits.goesTo->byFile) : nullptr;
    return named != nullptr ? named->path : std::string();
}

bool DataWindow::Copy(const Entry& entry) {
    const std::string index = entry.kind->index;
    notCopied_ = Do(op::kCopy, entry, [&](Json::Writer& writer) {
        writer.Key(arg::kNewId);
        writer.String(newId_);
    });
    if (!notCopied_.empty()) return false;
    DoneOnPage(index, index);
    return GoTo(session_.changed);
}

// ---- the list

const char* DataWindow::StateOf(const std::string& path) const {
    const auto where = notInFile_.find(path);
    return where == notInFile_.end() ? nullptr : where->second == KeptIn::Nowhere ? "window.unsaved" : "data.draft";
}

std::string DataWindow::NameOf(const Gui::Speech& speech, const Entry& entry) const {
    return !entry.kind->IsOneFile() ? Document().All().TitleOf(entry) : speech(entry.kind->label);
}

std::string DataWindow::NameWithKind(const Gui::Speech& speech, const Entry& entry, const std::string_view between) const {
    const std::string name = NameOf(speech, entry);
    return !entry.kind->IsOneFile() ? speech(entry.kind->label) + std::string(between) + name : name;
}

std::string DataWindow::NameAt(const Gui::Speech& speech, const std::string_view path) const {
    if (const Entry* const entry = Document().All().EntryAt(path)) return NameWithKind(speech, *entry, "  ");
    const RecordKind* const kind = IndexOf(path);
    return kind != nullptr ? speech(kind->label) : std::string();
}

bool DataWindow::IsFound(const Gui::Speech& speech, const Entry& entry) const {
    return Gui::Contains(NameOf(speech, entry), filter_) || Gui::Contains(IdOf(entry), filter_);
}

void DataWindow::DrawState(const Gui::Speech& speech, const std::string& path) const {
    const char* const state = StateOf(path);
    if (state == nullptr) return;
    ImGui::SameLine();
    Gui::Colored(color::kWarning, speech(state));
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
        if (!kind.hasPage) continue;
        std::vector<const Entry*> listed;
        if (const auto* const entries = all.Of(kind.name)) {
            for (const Entry& entry : *entries) {
                if (IsFound(speech, entry)) listed.push_back(&entry);
            }
        }
        if (!filter_.empty() && listed.empty()) continue;
        if (kind.IsOneFile()) { // nothing is under it
            constexpr ImGuiTreeNodeFlags kLeaf = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            ImGui::TreeNodeEx((speech(kind.label) + "###" + kind.name).c_str(), kLeaf | (place == kind.file ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None));
            if (ImGui::IsItemClicked()) wanted = kind.file;
            if (reveal_ && place == kind.file) ImGui::SetScrollHereY();
            DrawState(speech, kind.file);
            continue;
        }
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
            DrawState(speech, entry->path);
        }
        ImGui::TreePop();
    }
    reveal_ = false;
    if (wanted.empty()) return;
    GoTo(wanted);
    reveal_ = false; // it is under the mouse
}

// ---- the page

std::optional<Use> DataWindow::DrawPage(const Gui::Speech& speech) {
    if (drawn_ != Place()) {
        drawn_ = Place();
        notChanged_.clear();
        notHeard_.clear();
        refused_.reset();
        ImGui::SetScrollY(0); // a field that is gone to is scrolled to after this
    }
    DrawNotice(speech);
    if (const Entry* const entry = Shown()) return DrawRecord(speech, *entry);
    DrawKind(speech, ShownKind());
    return std::nullopt;
}

void DataWindow::DrawRefused(const Gui::Speech& speech) const {
    for (const auto& [word, why] : {std::pair{"data.not_heard", &notHeard_}, {"data.cannot_change", &notChanged_}}) {
        if (why->empty()) continue;
        Gui::ColoredWrapped(color::kError, speech(word));
        Gui::ColoredWrapped(color::kMuted, *why);
    }
}

void DataWindow::DrawNotice(const Gui::Speech& speech) {
    if (!saved_ && notSaved_.empty() && notChanged_.empty() && notHeard_.empty()) return;
    DrawRefused(speech);
    if (!notSaved_.empty()) {
        Gui::ColoredWrapped(color::kError, speech("save.failed"));
        Gui::ColoredWrapped(color::kMuted, notSaved_);
    }
    if (saved_) {
        if (std::ranges::all_of(*saved_, [](const auto& one) { return one.second && one.second->state == SaveState::Saved; })) {
            Gui::Colored(color::kGreen, speech("save.done"));
        }
        Gui::DrawLeftOut(speech, *saved_);
    }
    ImGui::Separator();
}

std::optional<Use> DataWindow::DrawRecord(const Gui::Speech& speech, const Entry& entry) {
    Gui::Title(NameOf(speech, entry));
    Gui::ColoredWrapped(color::kMuted, !entry.kind->IsOneFile() ? speech(entry.kind->label) + "  " + IdOf(entry) + "  " + entry.path : entry.path);
    if (const char* const state = StateOf(entry.path)) Gui::Colored(color::kWarning, speech(state));
    if (!entry.kind->newFile.empty() && entry.content) {
        if (DrawCopy(speech, entry)) return std::nullopt;
        ImGui::SameLine();
        std::optional<Use> used;
        if (DrawRemove(speech, entry, used)) return std::nullopt;
        if (used) return GoTo(used->path, used->member) ? std::nullopt : used;
    }
    Problems own;
    for (const Problem& problem : problems_) {
        if (problem.path != entry.path) continue;
        own.push_back(problem);
        // With a field, it is at the field.
        if (problem.member.empty() || !entry.content) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    ImGui::Separator();
    if (!entry.content) return DrawUses(speech, entry);
    const Entry* const saved = Document().OnDisk().EntryAt(entry.path);
    const auto inFile = saved != nullptr && saved->content ? std::optional(saved->content->Root()) : std::nullopt;
    const Gui::Referred referred = Referred();
    Gui::ChancesShown chances{.refused = refused_};
    if (chance_ && chance_->path == entry.path && (editing_ == entry.path || Document().StepOf(entry.path) == chance_->step)) chances.last = chance_->change;
    ImGui::PushID(entry.path.c_str());
    const Gui::FieldEdits edits = Gui::DrawFields(speech, {.fields = entry.kind->fields, .things = {{entry.content->Root(), inFile}}, .problems = own,
                                                           .lists = Document().All().Lists(), .reveal = std::exchange(revealField_, {}), .referred = referred,
                                                           .id = entry.id, .idField = entry.kind->id, .goes = Goes(), .notHeard = NotHeardIn(entry), .chances = chances});
    ImGui::PopID();
    ImGui::Separator();
    auto use = DrawUses(speech, entry);
    const std::string next = AskedIn(entry, edits);
    Apply(entry, edits, Place()); // it is no more after this
    if (!next.empty()) GoTo(next);
    if (use && GoTo(use->path, use->member)) use.reset();
    return use;
}

std::optional<Use> DataWindow::DrawFieldsOf(const Gui::Speech& speech, const std::string& path, const std::string& row, std::vector<std::string> elsewhere) {
    const Entry* const entry = Document().All().EntryAt(path);
    if (entry == nullptr || !entry->content) return std::nullopt;
    const auto at = [&](const Entry& one) { return row.empty() ? std::optional(one.content->Root()) : FindValue(one.content->Root(), row); };
    const Field* const of = row.empty() ? nullptr : FindField(entry->kind->fields, entry->content->Root(), row);
    const auto now = at(*entry);
    if (!now || (!row.empty() && of == nullptr)) return std::nullopt;
    const Entry* const saved = Document().OnDisk().EntryAt(path);
    const std::string before = row.empty() ? std::string() : row + ".";
    Problems own;
    for (const Problem& problem : problems_) {
        if (problem.path != path) continue;
        // With all of the row.
        if (!row.empty() && problem.member == row) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        if (!problem.member.starts_with(before)) continue;
        own.push_back(problem);
        own.back().member.erase(0, before.size());
    }
    if (row.empty()) elsewhere.push_back(entry->kind->id);
    const Gui::Referred referred = Referred();
    ImGui::PushID((path + row).c_str());
    Gui::FieldEdits edits = Gui::DrawFields(speech, {.fields = of != nullptr ? of->fields : entry->kind->fields, .things = {{*now, saved != nullptr && saved->content ? at(*saved) : std::nullopt}},
                                                     .problems = own, .lists = Document().All().Lists(), .referred = referred, .goes = Goes(), .notHeard = row.empty() ? NotHeardIn(*entry) : nullptr, .elsewhere = std::move(elsewhere)});
    ImGui::PopID();
    DrawRefused(speech);
    auto use = row.empty() ? DrawUses(speech, *entry) : std::nullopt;
    if (std::string next = AskedIn(*entry, edits); !next.empty()) use = Use{.path = std::move(next), .object = std::nullopt, .member = {}};
    for (Gui::FieldEdits::Edit& edit : edits.made) edit.member.insert(0, before);
    Apply(*entry, edits, {}); // it is no more after this
    return use;
}

std::optional<Use> DataWindow::DrawUses(const Gui::Speech& speech, const Entry& entry) const {
    const Records& all = Document().All();
    // Of one that nothing can refer to there is nothing to say: what plays a map is no kind of data.
    const auto canName = [&](const auto& kind) { return Names(kind.fields, entry.kind->name); };
    if (std::ranges::none_of(all.Kinds().records, canName) && std::ranges::none_of(all.Kinds().kinds, canName)) return std::nullopt;
    const std::vector<Use> uses = all.UsesOf(entry);
    Gui::Colored(color::kMuted, speech(uses.empty() ? "data.no_uses" : "data.uses", {{"count", std::to_string(uses.size())}}));
    std::optional<Use> clicked;
    for (std::size_t i = 0; i < uses.size(); ++i) {
        const Use& use = uses[i];
        std::string line = use.path;
        if (const Entry* const other = all.EntryAt(use.path)) {
            line = NameWithKind(speech, *other, "  ") + "  " + Gui::NameOfPlace(speech, other->kind->fields, other->content->Root(), use.member);
        } else if (const auto thing = use.object ? all.ThingAt(use.path, *use.object) : std::nullopt) {
            const auto map = std::ranges::find(all.Game().maps, std::optional(use.path), &MapEntry::scene);
            line = speech("data.map") + "  " + (map != all.Game().maps.end() ? map->id : use.path) + "  " + speech(thing->kind->label) + " " + std::to_string(*use.object) + "  " +
                   Gui::NameOfPlace(speech, thing->kind->fields, thing->data, use.member);
        }
        if (!MayLead(use.path)) ImGui::TextUnformatted(line.c_str());
        else if (ImGui::Selectable((line + "###use" + std::to_string(i)).c_str())) clicked = use;
    }
    return clicked;
}

bool DataWindow::DrawCopy(const Gui::Speech& speech, const Entry& entry) {
    if (ImGui::Button((speech("data.copy") + "###copy").c_str())) {
        newId_ = IdOf(entry);
        notCopied_.clear();
        ImGui::OpenPopup("copy");
    }
    if (!Gui::BeginPopupUnder("copy")) return false;
    Gui::Colored(color::kMuted, speech("data.new_id"));
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const bool entered = ImGui::InputText("##new_id", &newId_, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    if (!notCopied_.empty()) {
        Gui::Colored(color::kError, speech("data.cannot_copy"));
        Gui::Colored(color::kMuted, notCopied_);
    }
    const bool isMade = (ImGui::Button((speech("data.copy_now") + "###copy_now").c_str()) || entered) && Copy(entry);
    if (isMade) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return isMade;
}

bool DataWindow::DrawRemove(const Gui::Speech& speech, const Entry& entry, std::optional<Use>& used) {
    if (ImGui::Button((speech("data.remove") + "###remove").c_str())) {
        notRemoved_.clear();
        ImGui::OpenPopup("remove");
    }
    if (!Gui::BeginPopupUnder("remove")) return false;
    bool isRemoved = false;
    if (!Document().All().UsesOf(entry).empty()) {
        Gui::Colored(color::kError, speech("data.remove_used"));
        used = DrawUses(speech, entry);
    } else {
        ImGui::TextUnformatted(speech("data.remove_asks", {{"name", Document().All().TitleOf(entry)}}).c_str());
        Gui::Colored(color::kWarning, speech("data.remove_saves", {{"id", IdOf(entry)}}));
        Gui::Colored(color::kMuted, speech("data.remove_file"));
        Gui::Colored(color::kMuted, speech("data.remove_undo", {{"kind", speech(entry.kind->label)}, {"key", std::string(Gui::kCommandKey)}}));
        if (!notRemoved_.empty()) {
            Gui::Colored(color::kError, speech("data.cannot_change"));
            Gui::Colored(color::kMuted, notRemoved_);
        }
        if (ImGui::Button((speech("data.remove_now") + "###remove_now").c_str())) {
            notRemoved_ = Do(op::kRemove, entry, [](Json::Writer&) {});
            isRemoved = notRemoved_.empty();
            if (isRemoved) DoneOnPage(ShownKind().index, ShownKind().index);
        }
    }
    if (isRemoved || used) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return isRemoved;
}

void DataWindow::DrawNames(const Gui::Speech& speech, const RecordKind& kind) {
    const Records& all = Document().All();
    const auto* const entries = all.Of(kind.name);
    std::string wanted;
    if (entries == nullptr || !ImGui::BeginTable("records", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) return;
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
    if (!wanted.empty()) GoTo(wanted);
}

void DataWindow::DrawKind(const Gui::Speech& speech, const RecordKind& kind) {
    Gui::Title(speech(kind.label));
    Gui::ColoredWrapped(color::kMuted, kind.index);
    for (const Problem& problem : problems_) {
        if (problem.path == kind.index) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
    }
    if (RecordTable::ColumnsOf(kind).empty()) return DrawNames(speech, kind);
    const auto asked = table_.Draw(speech, {.kind = kind, .now = Document().All(), .saved = Document().OnDisk(), .problems = problems_,
                                            .stateOf = [&](const std::string& path) { const char* const state = StateOf(path); return state != nullptr ? speech(state) : std::string(); },
                                            .isEdited = !editing_.empty()});
    for (const auto& [entry, edits] : asked.edits) Apply(entry, edits, Place());
    if (!asked.goesTo.empty()) GoTo(asked.goesTo);
}

const Problem* DataWindow::DrawProblems(const Gui::Speech& speech, const bool saysWhyNot) const {
    if (saysWhyNot && unheard_) Gui::ColoredWrapped(color::kWarning, speech(unheard_->word, unheard_->values));
    const Problem* clicked = nullptr;
    for (std::size_t i = 0; i < problems_.size(); ++i) {
        const Problem& problem = problems_[i];
        const Entry* const entry = Document().All().EntryAt(problem.path);
        std::string line = entry != nullptr ? NameWithKind(speech, *entry, " ") : problem.path;
        if (problem.object) line += " " + std::to_string(*problem.object);
        if (!problem.member.empty()) {
            line += "  " + (entry != nullptr && entry->content ? Gui::NameOfPlace(speech, entry->kind->fields, entry->content->Root(), problem.member) : problem.member);
        }
        line += "  " + problem.Message(speech.words, speech.language);
        ImGui::PushStyleColor(ImGuiCol_Text, Gui::ColorOf(problem.severity));
        if (!MayLead(problem.path)) ImGui::TextUnformatted(line.c_str());
        else if (ImGui::Selectable((line + "###data" + std::to_string(i)).c_str())) clicked = &problem;
        ImGui::PopStyleColor();
        if (!problem.detail.empty()) ImGui::SetItemTooltip("%s", problem.detail.c_str());
    }
    return clicked;
}

std::vector<Gui::Hint> DataWindow::Hints(const Gui::Speech& speech) const {
    std::vector<Gui::Hint> hints;
    const auto add = [&](const char* key, const char* does) { hints.push_back({speech(key), speech(does)}); };
    const RecordKind& kind = ShownKind();
    if (Shown() == nullptr && !RecordTable::ColumnsOf(kind).empty()) {
        add("hint.data_column", "hint.data_sort");
        add("hint.data_column_menu", "hint.data_columns");
        add("hint.data_value", "hint.data_change");
    } else if (Shown() != nullptr && HasChances(kind.fields)) {
        add("hint.data_chance", "hint.data_change");
    } else {
        add("hint.data_kind", "hint.data_all");
    }
    // There a name is also what a row gives, and a click changes that.
    if (Shown() == nullptr || !HasChances(kind.fields)) add("hint.data_record", "hint.data_one");
    else add("hint.data_record", "field.give_another");
    hints.push_back({std::string(Gui::kCommandKey) + " Z", speech("window.undo")});
    return hints;
}

} // namespace editor::data::gui
