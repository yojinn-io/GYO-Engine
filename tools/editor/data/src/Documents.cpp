#include "editor/data/Documents.hpp"

#include "editor/data/Batch.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include <algorithm>
#include <utility>

namespace editor::data {

namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error UnknownOne(std::string message, std::string which) { return Error::Make(ErrorCode::Unknown, std::move(message), std::move(which)); }
Error Cannot(std::string message, std::string which) { return Error::Make(ErrorCode::CannotPlace, std::move(message), std::move(which)); }

// How the index writes a file: from its own folder.
std::string NameIn(const std::string& index, const std::string& path) {
    const std::size_t folder = index.rfind('/');
    return folder != std::string::npos && path.starts_with(index.substr(0, folder + 1)) ? path.substr(folder + 1) : path;
}

std::optional<Asset::Content> CatalogsOf(const Project& project) {
    auto catalogs = Asset::ReadContent(project.content);
    return catalogs ? std::optional(std::move(*catalogs)) : std::nullopt;
}

// In whatever order: a save puts what is referred to first.
bool NameTheSame(const Records& one, const Records& other, const RecordKind& kind) {
    const auto* const a = one.Of(kind.name);
    const auto* const b = other.Of(kind.name);
    return a != nullptr && b != nullptr && std::ranges::is_permutation(*a, *b, {}, &Entry::path, &Entry::path);
}

} // namespace

Documents::Documents(std::shared_ptr<const Project> project, Workspace workspace)
    : project_(std::move(project)), workspace_(std::move(workspace)), disk_(Records::Read(project_)), all_(std::make_shared<const Records>(disk_)), catalogs_(CatalogsOf(*project_)) {}

Documents Documents::Open(std::shared_ptr<const Project> project, Workspace workspace) {
    Documents opened(std::move(project), std::move(workspace));
    auto drafts = Drafts(opened.disk_, opened.workspace_, &opened.draftsLeft_);
    // Whether a new one is wanted is known from its index.
    std::ranges::stable_partition(drafts, [&](const SaveRequest& one) { return opened.IndexOf(one.contentPath) != nullptr; });
    for (SaveRequest& one : drafts) opened.TakeUp(std::move(one));
    return opened;
}

void Documents::Follow(const Project& again, const std::span<const std::string> written) {
    for (const std::string& path : written) {
        documents_.erase(path);
        indexSteps_.erase(path);
    }
    // One that is as it was saved has nothing to lose.
    std::erase_if(documents_, [&](const auto& one) {
        const auto& [path, document] = one;
        if (document.kept || IndexOf(path) != nullptr || VersionOf(document.file.Write()) != document.base) return false;
        const auto there = VersionOfFile(project_->PathOf(path));
        return there && *there && *there != document.base;
    });
    Project now = *project_; // its description stays: the documents are of its kinds
    now.catalogs = again.catalogs;
    now.lists = again.lists;
    now.maps = again.maps;
    project_ = std::make_shared<const Project>(std::move(now));
    ReadDisk();
}

void Documents::ReadDisk() {
    disk_ = Records::Read(project_);
    catalogs_ = CatalogsOf(*project_);
    Derive();
}

void Documents::Derive() {
    Records::Changes changes;
    for (const auto& [path, document] : documents_) changes.emplace(path, document.file.Now());
    all_ = std::make_shared<const Records>(disk_.With(changes));
}

void Documents::TakeUp(SaveRequest draft) {
    const std::string path = draft.contentPath;
    // Another workspace's: they are no records, so nothing here says whether they are wanted.
    if (disk_.IsScene(path) || project_->description.IsAssetFile(path)) return;
    const RecordKind* const index = IndexOf(path);
    auto content = FileContent::Read(draft.document.text, path);
    const auto there = VersionOfFile(project_->PathOf(path));
    if (!content || !there || (index != nullptr && disk_.With({{path, *content}}).Of(index->name) == nullptr)) {
        draftsLeft_.push_back({.severity = Severity::Warning, .path = path, .message = Phrase{"save.unread_draft", {{"file", workspace_.PathOf(KeptKind::Draft, path)}}}});
        return;
    }
    // A save that stopped on the way has written some of them.
    const bool isWritten = index != nullptr ? NameTheSame(disk_.With({{path, *content}}), disk_, *index) : *there == VersionOf(draft.document.text);
    const bool isWanted = index != nullptr || all_->EntryAt(path) != nullptr;
    if (!isWanted || (!isWritten && *there != draft.document.base)) {
        // What it was made from is not there any more: a save would refuse it for good.
        const std::string name = Workspace::OneMoreOf(path);
        auto aside = workspace_.Keep(KeptKind::SetAside, name, draft.document);
        if (aside) aside = workspace_.Drop(KeptKind::Draft, path);
        draftsLeft_.push_back({.severity = Severity::Warning, .path = path,
                               .message = Phrase{"save.draft_set_aside", {{"file", path}, {"aside", workspace_.PathOf(KeptKind::SetAside, name)}}},
                               .detail = aside ? "" : Base::Describe(aside.error())});
        return;
    }
    Document document{DataFile::New(std::move(*content), path), *there};
    document.kept = document.file.StepNumber();
    documents_.emplace(path, std::move(document));
    Derive();
}

const RecordKind* Documents::IndexOf(const std::string_view path) const {
    const auto kind = std::ranges::find_if(project_->description.records, [&](const RecordKind& one) { return !one.IsOneFile() && one.index == path; });
    return kind == project_->description.records.end() ? nullptr : &*kind;
}

bool Documents::IsUnlisted(const std::string& path) const { return IndexOf(path) == nullptr && all_->EntryAt(path) == nullptr; }

bool Documents::IsDone(const std::string& path, const Document& document) const {
    if (const RecordKind* const index = IndexOf(path)) return NameTheSame(*all_, disk_, *index);
    // One that is taken back goes with what its index says.
    return IsUnlisted(path) || (disk_.EntryAt(path) != nullptr && VersionOf(document.file.Write()) == document.base);
}

Problems Documents::Check() const {
    Problems problems = all_->Wrong();
    if (!catalogs_) return problems;
    for (Problem& problem : Unregistered(*all_, *catalogs_)) {
        // The save registers what is new.
        if (disk_.EntryAt(problem.path) != nullptr) problems.push_back(std::move(problem));
    }
    return problems;
}

Result<Entry> Documents::Find(const std::string_view kind, const std::string_view record) const {
    const RecordKind* const known = project_->description.FindRecord(kind);
    if (known == nullptr || !known->hasPage) return Base::Err(UnknownOne("the game has no such kind of data to open", std::string(kind)));
    const Entry* entry = known->id.empty() ? nullptr : all_->Find(kind, record, false);
    if (entry == nullptr) entry = all_->Find(kind, record, true);
    if (entry == nullptr) return Base::Err(UnknownOne("there is no such record", std::string(record)));
    if (!entry->content) return Base::Err(Error::Make(ErrorCode::ReadFailed, "the record cannot be read", entry->path));
    return *entry;
}

Result<Documents::Document*> Documents::OpenOne(const std::string& path) {
    if (const auto open = documents_.find(path); open != documents_.end()) return &open->second;
    if (const auto draft = workspace_.Read(KeptKind::Draft, path); !draft) {
        return Base::Err(Error::Make(ErrorCode::ReadFailed, "its draft cannot be read, and a save would write over it", Base::Describe(draft.error())));
    }
    auto text = ReadText(project_->PathOf(path));
    if (!text) return Base::Err(std::move(text).error());
    const FileVersion version = VersionOf(*text);
    auto file = DataFile::Read(std::move(*text), path);
    if (!file) return Base::Err(std::move(file).error());
    // A place in it is one in what is shown.
    const Entry* const shown = all_->EntryAt(path);
    if (shown != nullptr && (!shown->content || shown->content->Text() != file->Now()->Text())) {
        return Base::Err(Error::Make(ErrorCode::ChangedOutside, "it changed outside the editor: open the game again", path));
    }
    return &documents_.emplace(path, Document{std::move(*file), version}).first->second;
}

Result<Documents::Document*> Documents::OpenIndex(const RecordKind& kind) {
    const auto index = OpenOne(kind.index);
    if (!index) return Base::Err(index.error());
    // One with a name that is none, or is there twice, would lose it in a save.
    const auto rows = detail::RequireArray((*index)->file.Now()->Data(), kind.member, kind.index);
    const auto* const entries = all_->Of(kind.name);
    if (!rows || entries == nullptr || rows->Size() != entries->size()) return Base::Err(detail::Invalid("the index is not right: put it right first", kind.index));
    return *index;
}

Result<void> Documents::List::CanShare(const std::optional<std::size_t> row, const std::optional<std::size_t> payer) const {
    if (most == 0) return Base::Err(UnknownOne("none of the list is picked by chance", place));
    if (!notWeight.empty()) return Base::Err(detail::Invalid("not a weight: put it right first", notWeight));
    if (payer && (*payer >= size || payer == row)) return Base::Err(UnknownOne("the list has no such other row", std::to_string(*payer)));
    return {};
}

Result<Documents::List> Documents::ListAt(const std::string& path, const std::string_view place) const {
    const Entry* const entry = all_->EntryAt(path);
    const Field* const field = entry != nullptr && entry->content ? FindField(entry->kind->fields, entry->content->Root(), place) : nullptr;
    if (field == nullptr || field->type != FieldType::List) return Base::Err(UnknownOne("the record has no such list", path + " " + std::string(place)));
    List list{std::string(place), field};
    if (const auto value = FindValue(entry->content->Root(), place)) {
        const auto rows = value->AsArray();
        if (!rows) return Base::Err(detail::Invalid("not a list: put it right first", list.place));
        list.size = rows->Size();
        list.isThere = true;
    }
    if (field->chances.empty()) return list;
    const std::vector<Field>& shared = field->fields.front().fields;
    list.most = static_cast<std::uint64_t>(*std::ranges::find(shared, field->chances, &Field::name)->max); // there, or it is not read
    for (std::size_t at = 0; at < list.size; ++at) {
        const auto written = FindValue(entry->content->Root(), list.WeightAt(at));
        const auto weight = written ? written->AsUint64() : Json::JsonResult<std::uint64_t>(0);
        if (!weight || *weight == 0 || *weight > list.most) {
            list.notWeight = list.WeightAt(at);
            return list;
        }
        list.chances.weights.push_back(*weight);
    }
    const auto open = documents_.find(path);
    const Chances* const set = open == documents_.end() ? nullptr : open->second.file.ChancesOf(list.place);
    if (set != nullptr && set->weights == list.chances.weights) list.chances = *set;
    return list;
}

Result<std::pair<Documents::List, std::size_t>> Documents::RowAt(const std::string& path, const std::string_view row) const {
    const auto steps = detail::StepsOf(row);
    const auto* const at = steps ? std::get_if<std::size_t>(&steps->back()) : nullptr;
    if (at == nullptr) return Base::Err(UnknownOne("not a row of a list, as pools[0].entries[2] is", std::string(row)));
    auto list = ListAt(path, row.substr(0, row.rfind('[')));
    if (!list) return Base::Err(std::move(list).error());
    if (*at >= list->size) return Base::Err(UnknownOne("the list has no such row", std::string(row)));
    return std::pair(std::move(*list), *at);
}

Result<void> Documents::Commit(const std::string& path, const std::vector<Change>& changes, const std::map<std::string, Chances>& chances) {
    const auto document = OpenOne(path);
    if (!document) return Base::Err(document.error());
    if (auto done = (*document)->file.Set(changes, chances); !done) return done;
    Derive();
    return {};
}

Result<void> Documents::Commit(const std::string& path, std::vector<Change> changes, const List& list, const Chances& chances) {
    for (std::size_t at = 0; at < chances.weights.size(); ++at) changes.push_back({list.WeightAt(at), std::to_string(chances.weights[at])});
    return Commit(path, changes, {{list.place, chances}});
}

Result<void> Documents::Set(const std::string& path, const std::string_view member, const std::string_view value) {
    const Entry* const entry = all_->EntryAt(path);
    if (entry == nullptr || !entry->content) return Base::Err(UnknownOne("there is no such record", path));
    const Field* const field = FindField(entry->kind->fields, entry->content->Root(), member);
    if (field == nullptr) return Base::Err(UnknownOne("the record has no such field", std::string(member)));
    if (field->type == FieldType::Raw) return Base::Err(UnknownOne("the editor does not know what the field holds", std::string(member)));
    if (member == entry->kind->id) return Base::Err(UnknownOne("an id cannot be changed: others refer to it", std::string(member)));
    const auto given = Json::Parse(value);
    if (!given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), member)));
    const bool isNull = given->Root().GetKind() == Json::Kind::Null;
    return Commit(path, {{std::string(member), isNull ? std::nullopt : std::optional(std::string(value))}});
}

Result<std::string> Documents::AddRow(const std::string& path, const std::string_view place, std::optional<std::string> value,
                                      const std::optional<double> chance) {
    const auto list = ListAt(path, place);
    if (!list) return Base::Err(list.error());
    const Field& of = list->field->fields.front();
    if (of.type == FieldType::Raw) return Base::Err(UnknownOne("the editor does not know what the list holds", std::string(place)));
    if (chance || list->most > 0) {
        if (auto can = list->CanShare(); !can) return Base::Err(std::move(can).error());
    }
    if (list->size == 0 && chance && *chance != 1.0) return Base::Err(Cannot("the first of a list has all of the chance", std::string(place)));
    if (!value) {
        const auto now = FindValue(all_->EntryAt(path)->content->Root(), place);
        value = StartRow(*list->field, now, StartValue(of, all_->Lists(), all_->At()));
    }
    if (!value) return Base::Err(Cannot("a new one needs a value that is not in the description", std::string(place)));
    const auto given = Json::Parse(*value);
    if (!given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), place)));
    if (list->most > 0 && !given->Root().AsObject()) return Base::Err(detail::Invalid("a row with a chance is an object", std::string(place)));
    std::string row = detail::JoinPlace(place, list->size);
    const std::vector<Change> added{list->isThere ? Change{row, std::move(*value)} : Change{list->place, "[" + *value + "]"}};
    Result<void> done;
    if (list->most == 0) {
        done = Commit(path, added);
    } else if (list->size == 0) {
        done = Commit(path, added, *list, Chances{{1}});
    } else {
        const auto with = WithChance(list->chances, list->size, chance.value_or(kNewChance), list->most);
        if (!with) return Base::Err(Cannot("it cannot have that chance", Base::Describe(with.error())));
        done = Commit(path, added, *list, *with);
    }
    if (!done) return Base::Err(std::move(done).error());
    return row;
}

Result<void> Documents::RemoveRow(const std::string& path, const std::string_view row) {
    const auto found = RowAt(path, row);
    if (!found) return Base::Err(found.error());
    const auto& [list, at] = *found;
    const Change taken{std::string(row), std::nullopt};
    // One that is wrong can go as well; the others stay as they are then.
    if (!list.CanShare() || list.size == 1) return Commit(path, {taken});
    return Commit(path, {taken}, list, Without(list.chances, at));
}

Result<void> Documents::SetChance(const std::string& path, const std::string_view row, const double chance, const std::optional<std::size_t> payer) {
    const auto found = RowAt(path, row);
    if (!found) return Base::Err(found.error());
    const auto& [list, at] = *found;
    if (auto can = list.CanShare(at, payer); !can) return can;
    const auto with = payer ? WithChanceFrom(list.chances, at, *payer, chance, list.most) : WithChance(list.chances, at, chance, list.most);
    if (!with) return Base::Err(Cannot("it cannot have that chance", Base::Describe(with.error())));
    return Commit(path, {}, list, *with);
}

Result<std::vector<double>> Documents::ChancesOf(const std::string& path, const std::string_view place) const {
    const auto list = ListAt(path, place);
    if (!list) return Base::Err(list.error());
    if (auto can = list->CanShare(); !can) return Base::Err(std::move(can).error());
    std::vector<double> chances;
    for (std::size_t at = 0; at < list->size; ++at) chances.push_back(ChanceOf(list->chances, at));
    return chances;
}

Result<std::string> Documents::Copy(const Entry& from, const std::string_view id) {
    const RecordKind& kind = *from.kind;
    if (kind.newFile.empty()) return Base::Err(Cannot("the game takes no new ones of this kind", kind.name));
    const auto idField = std::ranges::find(kind.fields, kind.id, &Field::name);
    const auto given = Json::Parse(detail::Quoted(id));
    if (!given || !CheckValue(*idField, given->Root(), all_->Lists()).empty()) return Base::Err(Cannot("not an id: a to z, 0 to 9 and _", std::string(id)));
    std::string path = WithId(kind.newFile, id);
    const auto there = VersionOfFile(project_->PathOf(path));
    if (all_->Find(kind.name, id, false) != nullptr || !there || *there) return Base::Err(Cannot("there is one with that id, or its file", path));

    // The lines it says are its own too, where their ids were made from its own.
    std::vector<Change> changes{{kind.id, detail::Quoted(id)}};
    VisitValues(kind.fields, from.content->Data(), [&](const Field& field, const Json::Value& value, const std::string& member) {
        if (field.type != FieldType::Line || field.line.empty()) return;
        if (const auto line = value.AsObject(); line && detail::StringOr(*line, "line") == WithId(field.line, from.id)) {
            changes.push_back({detail::Join(member, "line"), detail::Quoted(WithId(field.line, id))});
        }
    });
    DataFile made = DataFile::New(from.content, path);
    if (auto done = made.Set(changes); !done) return Base::Err(std::move(done).error());
    const auto index = OpenIndex(kind);
    if (!index) return Base::Err(index.error());
    const std::size_t last = all_->Of(kind.name)->size();
    if (auto done = (*index)->file.Set({detail::JoinPlace(kind.member, last), detail::Quoted(NameIn(kind.index, path))}); !done) return Base::Err(std::move(done).error());
    IndexStep step{path};
    if (const auto before = documents_.find(path); before != documents_.end()) step.other = std::move(before->second.file);
    indexSteps_[kind.index].insert_or_assign((*index)->file.StepNumber(), std::move(step));
    // As it begins, with no step back to what it was copied from.
    documents_.insert_or_assign(path, Document{DataFile::New(made.Now(), path), {}});
    Derive();
    return path;
}

Result<void> Documents::Remove(const Entry& entry) {
    const RecordKind& kind = *entry.kind;
    if (kind.newFile.empty()) return Base::Err(Cannot("the game takes no new ones of this kind, so none goes", kind.name));
    if (const auto uses = all_->UsesOf(entry); !uses.empty()) return Base::Err(Cannot("it is used", uses.front().path + " " + uses.front().member));
    // What it says is held here from now on: the save takes the file away, and Undo may come after it.
    if (const auto open = OpenOne(entry.path); !open) return Base::Err(open.error());
    const auto index = OpenIndex(kind);
    if (!index) return Base::Err(index.error());
    const auto& entries = *all_->Of(kind.name);
    const auto row = static_cast<std::size_t>(std::ranges::find(entries, entry.path, &Entry::path) - entries.begin());
    if (auto done = (*index)->file.Set({detail::JoinPlace(kind.member, row), std::nullopt}); !done) return done;
    Derive();
    return {};
}

Result<void> Documents::BeginDrag(const std::string& path) {
    GYO_ASSERT(!IsDragged());
    const auto document = OpenOne(path);
    if (!document) return Base::Err(document.error());
    (*document)->file.BeginDrag();
    dragged_ = path;
    return {};
}

void Documents::EndDrag() {
    if (IsDragged()) documents_.at(std::exchange(dragged_, {})).file.EndDrag();
}

void Documents::CancelDrag() {
    if (!IsDragged()) return;
    documents_.at(std::exchange(dragged_, {})).file.CancelDrag();
    Derive();
}

bool Documents::CanUndo(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() && open->second.file.CanUndo();
}

bool Documents::CanRedo(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() && open->second.file.CanRedo();
}

std::uint64_t Documents::StepOf(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() ? open->second.file.StepNumber() : 0;
}

std::uint64_t Documents::NextStepOf(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() ? open->second.file.NextStepNumber() : 0;
}

bool Documents::Undo(const std::string& path) {
    const auto open = documents_.find(path);
    if (open == documents_.end()) return false;
    const std::uint64_t step = open->second.file.StepNumber();
    if (!open->second.file.Undo()) return false;
    Turn(path, step);
    Derive();
    return true;
}

bool Documents::Redo(const std::string& path) {
    const auto open = documents_.find(path);
    if (open == documents_.end() || !open->second.file.Redo()) return false;
    Turn(path, open->second.file.StepNumber());
    Derive();
    return true;
}

void Documents::Turn(const std::string& index, const std::uint64_t step) {
    const auto steps = indexSteps_.find(index);
    if (steps == indexSteps_.end()) return;
    const auto at = steps->second.find(step);
    if (at == steps->second.end() || !at->second.other) return;
    Document& document = documents_.at(at->second.path);
    std::swap(document.file, *at->second.other);
    if (document.kept) document.kept = 0; // the draft there is of no step of this one
}

std::string Documents::LastIn(const std::string& index) const {
    const auto open = documents_.find(index);
    const auto steps = indexSteps_.find(index);
    if (open == documents_.end() || steps == indexSteps_.end()) return {};
    const auto last = steps->second.find(open->second.file.StepNumber());
    return last == steps->second.end() ? std::string() : last->second.path;
}

std::vector<std::string> Documents::Unkept() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        const bool isKept = document.kept ? document.file.IsAt(*document.kept) : IsDone(path, document);
        if (!isKept && !IsUnlisted(path)) paths.push_back(path);
    }
    return paths;
}

std::vector<std::string> Documents::Drafted() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        if (document.kept) paths.push_back(path);
    }
    return paths;
}

std::vector<Candidate> Documents::Changed() const {
    std::vector<Candidate> changed;
    for (const auto& [path, document] : documents_) {
        if (!IsDone(path, document)) changed.push_back({path, document.file.Write()});
    }
    return changed;
}

Result<std::vector<SaveRequest>> Documents::BeginSave() {
    GYO_ASSERT(!IsDragged()); // what is written would be of no step
    std::vector<SaveRequest> requests;
    for (auto& [path, document] : documents_) {
        if (!IsDone(path, document)) {
            requests.push_back({path, {document.file.Write(), document.base}});
            continue;
        }
        // A draft of it would go along. There may be one that kept does not know of, when a save before stopped.
        if (auto dropped = workspace_.Drop(KeptKind::Draft, path); !dropped) return Base::Err(std::move(dropped).error());
        document.kept.reset();
    }
    for (const SaveRequest& one : requests) documents_.at(one.contentPath).kept = documents_.at(one.contentPath).file.StepNumber();
    return requests;
}

void Documents::EndSave(const PendingSave::Outcomes* const outcomes) {
    if (outcomes == nullptr) {
        // There may be a draft of each, and not of this step.
        for (auto& [path, document] : documents_) {
            if (!IsDone(path, document)) document.kept = 0;
        }
        return;
    }
    for (const auto& [path, outcome] : *outcomes) {
        const auto open = documents_.find(path);
        if (open == documents_.end()) continue;
        Document& document = open->second;
        if (outcome) {
            document.base = outcome->base;
            if (outcome->state == SaveState::Saved) document.kept.reset();
        } else if (const auto there = VersionOfFile(project_->PathOf(path))) {
            document.base = *there; // an index is written twice, and may have been once
        }
    }
    ReadDisk();
}

} // namespace editor::data
