#include "editor/data/Documents.hpp"

#include "IndexNames.hpp"
#include "editor/data/Batch.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <utility>

namespace editor::data {

using detail::Has;
using detail::ListText;
using detail::NamesIn;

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

} // namespace

Documents::Documents(std::shared_ptr<const Project> project, Workspace workspace)
    : project_(std::move(project)), workspace_(std::move(workspace)), disk_(Records::Read(project_)), all_(disk_) {}

Documents Documents::Open(std::shared_ptr<const Project> project, Workspace workspace) {
    Documents opened(std::move(project), std::move(workspace));
    opened.Look();
    return opened;
}

void Documents::Look() {
    disk_ = Records::Read(project_);
    auto catalogs = Asset::ReadContent(project_->content);
    catalogs_ = catalogs ? std::optional(std::move(*catalogs)) : std::nullopt;
    // A draft that was only taken up is another's: they may have taken it back.
    const auto isTheirs = [&](const auto& one) { return one.second.isTakenUp && !taken_.contains(one.first); };
    std::erase_if(documents_, isTheirs);
    std::erase_if(indexes_, isTheirs);
    for (auto& [path, document] : documents_) {
        if (taken_.contains(path)) continue;
        LookAt(path, document);
        FindPlace(path, document);
    }
    for (auto& [path, index] : indexes_) {
        if (!taken_.contains(path)) LookAtIndex(*IndexOf(path), index);
    }
    unread_.clear();
    auto drafts = Drafts(disk_, workspace_, &unread_);
    // An index is looked at with its files there.
    std::ranges::stable_partition(drafts, [&](const SaveRequest& one) { return IndexOf(one.contentPath) == nullptr; });
    for (SaveRequest& one : drafts) TakeUp(std::move(one));
    Derive();
}

void Documents::Derive() {
    Records::Changes changes;
    for (const auto& [path, document] : documents_) {
        if (!IsTakenBack(document)) changes.emplace(path, document.file.Now());
    }
    for (const auto& [path, index] : indexes_) {
        const RecordKind& kind = *IndexOf(path);
        const auto text = detail::WithMember(index.text, kind.member, ListText(NamesOf(kind, index)));
        if (!text) continue;
        if (auto content = FileContent::Read(*text, path)) changes.insert_or_assign(path, std::move(*content));
    }
    all_ = disk_.With(changes);
}

void Documents::LookAt(const std::string& path, Document& document) {
    auto there = ReadTextIfPresent(project_->PathOf(path));
    if (!there) return;
    const FileVersion version = *there ? VersionOf(**there) : FileVersion{};
    if (!version || version == document.base) return;
    if (document.draft && version == document.draft->version) {
        // Another save took the draft along.
        document.base = version;
        document.file.Holds(std::move(**there));
    } else if (!IsTakenBack(document) && !document.draft && IsInFile(document)) {
        auto file = DataFile::Read(std::move(**there), path);
        if (!file) return;
        document.file = std::move(*file);
        document.base = version;
    }
}

void Documents::FindPlace(const std::string& path, Document& document) {
    const auto there = VersionOfFile(project_->PathOf(path));
    if (!document.made || !there) return;
    Place& place = document.made->place;
    const bool isWanted = !IsTakenBack(document);
    const bool isListed = Lists(document.made->index, path);
    if (isWanted && (place == Place::InGame || place == Place::TakenOut)) {
        place = isListed ? Place::InGame : Place::TakenOut;
    } else if (!*there) {
        place = Place::Nowhere;
        document.base.reset();
        document.file.Holds(std::nullopt);
    } else if (isWanted || place == Place::Nowhere || place == Place::Written) {
        place = !document.base ? Place::Nowhere : isListed ? Place::InGame : Place::Written;
    }
}

void Documents::LookAtIndex(const RecordKind& kind, Index& index) {
    if (auto text = ReadText(project_->PathOf(kind.index)); text && NamesIn(*text, kind)) index.text = std::move(*text);
    const auto pathOf = [&](const std::string& name) { return Asset::ResolveReferencePath(kind.index, name).value_or(std::string()); };
    std::erase_if(index.added, [&](const std::string& name) {
        // Not one others put in under the same name.
        const auto document = documents_.find(pathOf(name));
        return Lists(kind.index, pathOf(name)) && (document == documents_.end() || document->second.base);
    });
    std::erase_if(index.removed, [&](const std::string& name) {
        const auto there = VersionOfFile(project_->PathOf(pathOf(name)));
        return !Lists(kind.index, pathOf(name)) && (!index.gone.contains(pathOf(name)) || (there && !*there));
    });
}

void Documents::TakeUp(SaveRequest draft) {
    const std::string path = draft.contentPath;
    if (disk_.IsScene(path) || documents_.contains(path) || indexes_.contains(path)) return;
    if (const RecordKind* const kind = IndexOf(path)) return TakeUpIndex(*kind, std::move(draft));
    const FileVersion version = VersionOf(draft.document.text);
    const auto there = VersionOfFile(project_->PathOf(path));
    if ((there && *there == version) || version == draft.document.base) {
        // Already in the game's file, or without a change of its own: its save did not get to its end. Left there, it
        // would be another's once the file changes; if it cannot go, it is passed over all the same.
        static_cast<void>(workspace_.Drop(KeptKind::Draft, path));
        return;
    }
    auto content = FileContent::Read(draft.document.text, path);
    if (!content) {
        unread_.push_back({.path = path, .message = Phrase{"save.unread_draft", {{"file", workspace_.PathOf(KeptKind::Draft, path)}}}});
        return;
    }
    Document document{DataFile::New(std::move(*content), path), draft.document.base};
    document.draft = Draft{document.file.StepNumber(), version};
    document.isTakenUp = true;
    documents_.emplace(path, std::move(document));
}

void Documents::TakeUpIndex(const RecordKind& kind, SaveRequest draft) {
    const auto was = NamesIn(draft.document.was.value_or(std::string()), kind);
    const auto mine = NamesIn(draft.document.text, kind);
    if (!was || !mine) {
        unread_.push_back({.path = kind.index, .message = Phrase{"save.unread_draft", {{"file", workspace_.PathOf(KeptKind::Draft, kind.index)}}}});
        return;
    }
    Index index{draft.document.text};
    index.draft = Draft{index.made.Last().number, VersionOf(draft.document.text)};
    index.isTakenUp = true;
    index.gone = std::move(draft.document.gone);
    std::ranges::copy_if(*mine, std::back_inserter(index.added), [&](const std::string& name) { return !Has(*was, name); });
    std::ranges::copy_if(*was, std::back_inserter(index.removed), [&](const std::string& name) { return !Has(*mine, name); });
    LookAtIndex(kind, index);
    if (index.added.empty() && index.removed.empty()) static_cast<void>(workspace_.Drop(KeptKind::Draft, kind.index)); // done, as above
    else indexes_.emplace(kind.index, std::move(index));
}

Error Documents::LookedAgain(const std::string& path) {
    Look();
    return Error::Make(ErrorCode::ChangedOutside, "it was changed outside meanwhile, and has been read again: look at it first", path);
}

const RecordKind* Documents::IndexOf(const std::string_view path) const {
    const auto kind = std::ranges::find(project_->description.records, path, &RecordKind::index);
    return kind == project_->description.records.end() ? nullptr : &*kind;
}

bool Documents::Lists(const std::string& index, const std::string& path) const {
    const Entry* const entry = disk_.EntryAt(path);
    return entry != nullptr && entry->kind->index == index;
}

Documents::ToDo Documents::ToDoOf(const std::string& path, const Index& index) const {
    ToDo todo{index.added, index.removed, index.gone};
    for (const std::uint64_t number : index.made.Current()) {
        const auto one = std::ranges::find_if(documents_, [&](const auto& document) { return document.second.made && document.second.made->number == number; });
        if (one == documents_.end()) continue; // another was made in the place of one others took out
        const Place place = one->second.made->place;
        if (place != Place::InGame && place != Place::TakenOut) todo.added.push_back(NameIn(path, one->first));
    }
    for (const auto& [record, document] : documents_) {
        if (!IsTakenBack(document) || document.made->index != path || !document.base || document.made->place == Place::TakenOut) continue;
        todo.removed.push_back(NameIn(path, record));
        todo.gone.insert_or_assign(record, *document.base);
    }
    return todo;
}

std::vector<std::string> Documents::TheirNames(const RecordKind& kind, const Index& index) const {
    const auto* const entries = disk_.Of(kind.name);
    if (entries == nullptr) return NamesIn(index.text, kind).value_or(std::vector<std::string>());
    std::vector<std::string> names;
    for (const Entry& entry : *entries) names.push_back(entry.name);
    return names;
}

std::vector<std::string> Documents::NamesOf(const RecordKind& kind, const Index& index) const {
    const ToDo todo = ToDoOf(kind.index, index);
    std::vector<std::string> names = TheirNames(kind, index);
    std::erase_if(names, [&](const std::string& name) { return Has(todo.removed, name); });
    std::ranges::copy_if(todo.added, std::back_inserter(names), [&](const std::string& name) { return !Has(names, name); });
    return names;
}

bool Documents::IsInFile(const Document& document) { return VersionOf(document.file.Write()) == document.base; }

bool Documents::IsTakenBack(const Document& document) const {
    if (!document.made) return false;
    const std::vector<std::uint64_t>& now = indexes_.at(document.made->index).made.Current();
    return std::ranges::find(now, document.made->number) == now.end();
}

Problems Documents::Check() const {
    Problems problems = all_.Wrong();
    if (!catalogs_) return problems;
    for (Problem& problem : Unregistered(all_, *catalogs_)) {
        // The save registers what is new.
        const auto document = documents_.find(problem.path);
        if (document == documents_.end() || document->second.base) problems.push_back(std::move(problem));
    }
    return problems;
}

Result<Entry> Documents::Find(const std::string_view kind, const std::string_view record) const {
    const RecordKind* const known = project_->description.FindRecord(kind);
    if (known == nullptr) return Base::Err(UnknownOne("the game has no such kind of data", std::string(kind)));
    const Entry* entry = known->id.empty() ? nullptr : all_.Find(kind, record, false);
    if (entry == nullptr) entry = all_.Find(kind, record, true);
    if (entry == nullptr) return Base::Err(UnknownOne("there is no such record", std::string(record)));
    if (!entry->content) return Base::Err(Error::Make(ErrorCode::ReadFailed, "the record cannot be read", entry->path));
    return *entry;
}

Result<void> Documents::HasNoDraft(const std::string& path) {
    const auto draft = workspace_.Read(KeptKind::Draft, path);
    if (!draft) return Base::Err(draft.error()); // a save would write over it
    if (!*draft) return {};
    if (std::ranges::find(unread_, path, &Problem::path) == unread_.end()) return Base::Err(LookedAgain(path));
    return Base::Err(Error::Make(ErrorCode::ReadFailed, "its draft cannot be read, and a save would write over it", workspace_.PathOf(KeptKind::Draft, path)));
}

Result<Documents::Document*> Documents::OpenOne(const std::string& path) {
    const auto open = documents_.find(path);
    // One that is changed here goes on; the save says when others have changed it too.
    if (open != documents_.end() && !IsInFile(open->second)) return &open->second;
    auto text = ReadText(project_->PathOf(path));
    if (!text) return Base::Err(std::move(text).error());
    const FileVersion version = VersionOf(*text);
    if (open != documents_.end()) return version == open->second.base ? Result<Document*>(&open->second) : Base::Err(LookedAgain(path));
    if (auto none = HasNoDraft(path); !none) return Base::Err(std::move(none).error());
    auto file = DataFile::Read(std::move(*text), path);
    if (!file) return Base::Err(std::move(file).error());
    // A place in it is one in what was shown.
    const Entry* const shown = all_.EntryAt(path);
    if (shown == nullptr || !shown->content || shown->content->Text() != file->Now()->Text()) return Base::Err(LookedAgain(path));
    return &documents_.emplace(path, Document{std::move(*file), version}).first->second;
}

Result<Documents::Index*> Documents::OpenIndex(const RecordKind& kind) {
    if (const auto open = indexes_.find(kind.index); open != indexes_.end()) return &open->second;
    auto text = ReadText(project_->PathOf(kind.index));
    if (!text) return Base::Err(std::move(text).error());
    if (!NamesIn(*text, kind)) return Base::Err(detail::Invalid("not an index: put it right first", kind.index));
    if (auto none = HasNoDraft(kind.index); !none) return Base::Err(std::move(none).error());
    return &indexes_.emplace(kind.index, Index{std::move(*text)}).first->second;
}

Result<void> Documents::List::CanShare(const std::optional<std::size_t> row, const std::optional<std::size_t> payer) const {
    if (most == 0) return Base::Err(UnknownOne("none of the list is picked by chance", place));
    if (!notWeight.empty()) return Base::Err(detail::Invalid("not a weight: put it right first", notWeight));
    if (payer && (*payer >= size || payer == row)) return Base::Err(UnknownOne("the list has no such other row", std::to_string(*payer)));
    return {};
}

Result<Documents::List> Documents::ListAt(const std::string& path, const std::string_view place) const {
    const Entry* const entry = all_.EntryAt(path);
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

Result<void> Documents::Commit(const std::string& path, const std::vector<Change> changes) {
    auto document = OpenOne(path);
    if (!document) return Base::Err(std::move(document).error());
    if (auto done = (*document)->file.Set(changes); !done) return done;
    (*document)->isTakenUp = false;
    Derive();
    return {};
}

Result<void> Documents::Commit(const std::string& path, std::vector<Change> changes, const List& list, const Chances& chances) {
    auto document = OpenOne(path);
    if (!document) return Base::Err(std::move(document).error());
    for (std::size_t at = 0; at < chances.weights.size(); ++at) changes.push_back({list.WeightAt(at), std::to_string(chances.weights[at])});
    if (auto done = (*document)->file.Set(changes, {{list.place, chances}}); !done) return done;
    (*document)->isTakenUp = false;
    Derive();
    return {};
}

Result<void> Documents::Set(const std::string& path, const std::string_view member, const std::string_view value) {
    const Entry* const entry = all_.EntryAt(path);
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
    if (!value) value = StartValue(of, all_.Lists(), all_.At());
    if (!value) return Base::Err(Cannot("a new one needs a value that is not in the description", std::string(place)));
    if (const auto given = Json::Parse(*value); !given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), place)));
    std::string row = detail::JoinPlace(place, list->size);
    const std::vector<Change> added{list->isThere ? Change{row, std::move(*value)} : Change{list->place, "[" + *value + "]"}};
    Result<void> done;
    if (list->most == 0) {
        done = Commit(path, added);
    } else if (list->size == 0) {
        done = Commit(path, added, *list, Chances{{1}});
    } else {
        const auto with = WithChance(list->chances, list->size, chance.value_or(kFirstChance), list->most);
        if (!with) return Base::Err(Cannot("it cannot have that chance", Base::Describe(with.error())));
        done = Commit(path, added, *list, *with);
    }
    if (!done) return Base::Err(std::move(done).error());
    return row;
}

Result<void> Documents::RemoveRow(const std::string& path, const std::string_view row, const std::optional<std::size_t> payer) {
    const auto found = RowAt(path, row);
    if (!found) return Base::Err(found.error());
    const auto& [list, at] = *found;
    if (payer) {
        if (auto can = list.CanShare(at, payer); !can) return can;
    }
    const Change taken{std::string(row), std::nullopt};
    // One that is wrong can go as well; the others stay as they are then.
    if (!list.CanShare() || list.size == 1) return Commit(path, {taken});
    return Commit(path, {taken}, list, Without(list.chances, at, payer));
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
    if (!given || !CheckValue(*idField, given->Root(), all_.Lists()).empty()) return Base::Err(Cannot("not an id: a to z, 0 to 9 and _", std::string(id)));
    std::string path = WithId(kind.newFile, id);
    if (taken_.contains(path)) return Base::Err(Error::Make(ErrorCode::Busy, "the one of that id before it is still being saved", path));
    const auto there = VersionOfFile(project_->PathOf(path));
    if (all_.Find(kind.name, id, false) != nullptr || !there || *there) return Base::Err(Cannot("there is one with that id, or its file", path));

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
    // As it begins, with no step back to what it was copied from.
    Document document{DataFile::New(made.Now(), path), {}};
    document.made = Made{kind.index, ++lastMade_};
    // The draft of one of that name that was taken back is still one from here.
    if (const auto before = documents_.find(path); before != documents_.end() && before->second.draft) document.draft = Draft{std::nullopt, before->second.draft->version};
    documents_.insert_or_assign(path, std::move(document));
    std::vector<std::uint64_t> all = (*index)->made.Current();
    all.push_back(lastMade_);
    (*index)->made.Commit(std::move(all));
    (*index)->isTakenUp = false;
    Derive();
    return path;
}

template <class Self, class Do>
bool Documents::OnSteps(Self& self, const std::string& path, const Do& act) {
    if (const auto index = self.indexes_.find(path); index != self.indexes_.end()) return act(index->second.made);
    const auto open = self.documents_.find(path);
    return open != self.documents_.end() && act(open->second.file);
}

bool Documents::CanUndo(const std::string& path) const { return OnSteps(*this, path, [](const auto& steps) { return steps.CanUndo(); }); }
bool Documents::CanRedo(const std::string& path) const { return OnSteps(*this, path, [](const auto& steps) { return steps.CanRedo(); }); }

bool Documents::Undo(const std::string& path) {
    const bool isDone = OnSteps(*this, path, [](auto& steps) { return steps.Undo(); });
    if (isDone) Derive();
    return isDone;
}

bool Documents::Redo(const std::string& path) {
    const bool isDone = OnSteps(*this, path, [](auto& steps) { return steps.Redo(); });
    if (isDone) Derive();
    return isDone;
}

std::vector<std::string> Documents::Unkept() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        const bool isKept = document.draft ? document.draft->step == document.file.StepNumber() : IsInFile(document);
        if (!isKept && !IsTakenBack(document)) paths.push_back(path);
    }
    for (const auto& [path, index] : indexes_) {
        const ToDo todo = ToDoOf(path, index);
        if (index.draft ? index.draft->step != index.made.Last().number : !todo.added.empty() || !todo.removed.empty()) paths.push_back(path);
    }
    std::ranges::sort(paths);
    return paths;
}

std::vector<std::string> Documents::Drafted() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        if (document.draft) paths.push_back(path);
    }
    for (const auto& [path, index] : indexes_) {
        if (index.draft) paths.push_back(path);
    }
    std::ranges::sort(paths);
    return paths;
}

std::vector<Candidate> Documents::Changed() const {
    std::vector<Candidate> changed;
    for (const auto& [path, document] : documents_) {
        const auto there = VersionOfFile(project_->PathOf(path));
        std::string text = document.file.Write();
        if (!IsTakenBack(document) && (!there || *there != VersionOf(text))) changed.push_back({path, std::move(text)});
    }
    for (const auto& [path, index] : indexes_) {
        const RecordKind& kind = *IndexOf(path);
        auto text = ReadText(project_->PathOf(path));
        auto file = text ? DataFile::Read(std::move(*text), path) : Base::Err(std::move(text).error());
        if (!file) continue; // the game says so
        const std::uint64_t read = file->StepNumber();
        if (file->Set({kind.member, ListText(NamesOf(kind, index))}) && file->StepNumber() != read) changed.push_back({path, file->Write()});
    }
    return changed;
}

Result<bool> Documents::IsAnothers(const std::string& path, std::optional<Draft>& draft, const std::string& text, const bool isTakenBack, const bool isInFile) {
    const auto there = workspace_.Read(KeptKind::Draft, path);
    const FileVersion kept = there && *there ? VersionOf((*there)->text) : FileVersion{};
    if (draft && (!there || kept != draft->version)) draft.reset();
    if (!draft) return !isTakenBack && !isInFile && (!there || (kept && kept != VersionOf(text)));
    if (!isTakenBack && !isInFile && draft->step) return false;
    // Of no use any more; what it says is nowhere else but where it is in the file.
    if (isTakenBack || !draft->step) {
        if (auto aside = workspace_.Keep(KeptKind::SetAside, Workspace::OneMoreOf(path), **there); !aside) return Base::Err(std::move(aside).error());
    }
    if (auto dropped = workspace_.Drop(KeptKind::Draft, path); !dropped) return Base::Err(std::move(dropped).error());
    draft.reset();
    return false;
}

Result<void> Documents::Save(const PendingSave::Plan plan, PendingSave::Ask ask, const PendingSave::Clock::time_point now) {
    if (saving_) return Base::Err(Error::Make(ErrorCode::Busy, "the save before this one goes on"));
    Look();
    leftOut_.clear();
    std::map<std::string, Taken, std::less<>> taken;
    std::vector<SaveRequest> requests;
    const auto take = [&](const std::string& path, std::optional<Draft>& draft, const std::uint64_t step, Kept kept, const bool isTakenBack, const bool isInFile) -> Result<void> {
        const auto isAnothers = IsAnothers(path, draft, kept.text, isTakenBack, isInFile);
        if (!isAnothers) return Base::Err(isAnothers.error());
        if (*isAnothers) leftOut_.emplace(path, SaveOutcome{SaveState::ChangedOutside, {"save.other_draft", {}}, kept.base});
        if (*isAnothers || isTakenBack) return {};
        taken.emplace(path, Taken{step, kept.text});
        requests.push_back({path, std::move(kept), isInFile});
        return {};
    };
    for (auto& [path, document] : documents_) {
        if (auto done = take(path, document.draft, document.file.StepNumber(), {document.file.Write(), document.base}, IsTakenBack(document), IsInFile(document)); !done) return done;
    }
    for (auto& [path, index] : indexes_) {
        const RecordKind& kind = *IndexOf(path);
        ToDo todo = ToDoOf(path, index);
        // As if its changing began now: with what it is to lose, also what it does not have any more, and without what it
        // is to get, also when others put in one of the same name.
        std::vector<std::string> was = TheirNames(kind, index);
        std::erase_if(was, [&](const std::string& name) { return Has(todo.added, name); });
        std::ranges::copy_if(todo.removed, std::back_inserter(was), [&](const std::string& name) { return !Has(was, name); });
        auto before = detail::WithMember(index.text, kind.member, ListText(was));
        auto text = detail::WithMember(index.text, kind.member, ListText(NamesOf(kind, index)));
        if (!before || !text) return Base::Err(!before ? before.error() : text.error());
        const bool isDone = todo.added.empty() && todo.removed.empty();
        if (auto done = take(path, index.draft, index.made.Last().number, {std::move(*text), VersionOf(index.text), std::move(*before), std::move(todo.gone)}, false, isDone); !done) return done;
    }
    auto save = PendingSave::Begin(project_, workspace_, requests, plan, std::move(ask), now);
    // Also when it stopped on the way: those that were written are from here.
    for (const SaveRequest& one : requests) {
        const auto there = one.isInFile ? Result<std::optional<Kept>>(std::nullopt) : workspace_.Read(KeptKind::Draft, one.contentPath);
        if (there && *there && (*there)->text == one.document.text) DraftOf(one.contentPath) = Draft{taken.at(one.contentPath).step, VersionOf(one.document.text)};
    }
    for (auto& [path, document] : documents_) {
        if (IsTakenBack(document) && document.base && document.made->place != Place::TakenOut) document.made->place = Place::Leaving;
    }
    if (!save) return Base::Err(std::move(save).error());
    saving_ = std::move(*save);
    taken_ = std::move(taken);
    return {};
}

std::optional<PendingSave::Outcomes> Documents::PollSave(const PendingSave::Clock::time_point now) {
    if (!saving_) return std::nullopt;
    auto outcomes = saving_->Poll(now);
    if (!outcomes) return std::nullopt;
    for (auto& [path, took] : taken_) {
        const auto outcome = outcomes->find(path);
        const SaveOutcome* const ended = outcome != outcomes->end() && outcome->second ? &*outcome->second : nullptr;
        std::optional<Draft>& draft = DraftOf(path);
        if (const auto there = workspace_.Read(KeptKind::Draft, path); there && draft) {
            const bool isLeft = ended != nullptr && ended->left && *there && (*there)->text == ended->left->text;
            if (!*there) draft.reset();
            else if (isLeft) draft->version = VersionOf(ended->left->text);
        }
        const auto document = documents_.find(path);
        if (ended == nullptr || ended->state != SaveState::Saved || document == documents_.end()) continue;
        document->second.base = ended->base;
        document->second.file.Holds(std::move(took.text));
    }
    for (auto& [path, outcome] : leftOut_) outcomes->insert_or_assign(path, std::move(outcome));
    saving_.reset();
    taken_.clear();
    Look();
    return outcomes;
}

std::optional<Documents::Draft>& Documents::DraftOf(const std::string& path) {
    const auto index = indexes_.find(path);
    return index != indexes_.end() ? index->second.draft : documents_.at(path).draft;
}

} // namespace editor::data
