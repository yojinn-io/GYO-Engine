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
    std::erase_if(documents_, [&](const auto& one) {
        const auto& [path, document] = one;
        return document.draft && !document.isCopy && !document.file.CanUndo() && !document.file.CanRedo() && !taken_.contains(path);
    });
    for (auto& [path, document] : documents_) {
        if (IndexOf(path) == nullptr && !taken_.contains(path)) LookAt(path, document);
    }
    for (auto& [path, document] : documents_) {
        if (const RecordKind* const kind = IndexOf(path)) LookAtIndex(*kind, document);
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
        if (!IsTakenBack(path, document)) changes.emplace(path, document.file.Now());
        const RecordKind* const kind = IndexOf(path);
        const auto text = kind == nullptr ? std::nullopt : std::optional(detail::WithMember(document.file.Now()->Text(), kind->member, ListText(NamesOf(*kind, document))));
        if (!text || !*text) continue;
        if (auto merged = FileContent::Read(**text, path)) changes.insert_or_assign(path, std::move(*merged));
    }
    all_ = disk_.With(changes);
}

void Documents::LookAt(const std::string& path, Document& document) {
    auto there = ReadTextIfPresent(project_->PathOf(path));
    if (!there) return;
    const FileVersion version = *there ? VersionOf(**there) : FileVersion{};
    if (version == document.base) return;
    if (document.draft && version == document.draft->version) {
        // Another save took the draft along.
        document.base = version;
        document.file.Holds(std::move(**there));
    } else if (IsTakenBack(path, document)) {
        if (version) return; // others wrote into it: it does not go
        document.base.reset();
        document.file.Holds(std::nullopt);
    } else if (version && !document.draft && IsInFile(path, document)) {
        auto file = DataFile::Read(std::move(**there), path);
        if (!file) return;
        document.file = std::move(*file);
        document.base = version;
    }
}

void Documents::LookAtIndex(const RecordKind& kind, Document& index) {
    const auto* const entries = disk_.Of(kind.name);
    const auto was = NamesIn(*index.was, kind);
    const auto mine = NamesIn(index.file.Now()->Text(), kind);
    if (entries == nullptr || !was || !mine) return;
    const auto isThere = [&](const std::string& name) { return std::ranges::find(*entries, name, &Entry::name) != entries->end(); };
    // What was put in here and is there, with its file: not one others put in under the same name.
    const auto wentIn = [&](const std::string& name) {
        const auto path = Asset::ResolveReferencePath(kind.index, name);
        const auto document = path ? documents_.find(*path) : documents_.end();
        return isThere(name) && (document == documents_.end() || document->second.base);
    };
    std::vector<std::string> names;
    for (const std::string& name : *was) {
        const auto path = Asset::ResolveReferencePath(kind.index, name);
        const auto out = path ? index.gone.find(*path) : index.gone.end();
        if (isThere(name) || out == index.gone.end()) {
            if (isThere(name) || Has(*mine, name)) names.push_back(name);
            continue;
        }
        // It went out from here. Put in again since, it is a new one; otherwise its file may still have to go.
        const auto there = VersionOfFile(project_->PathOf(*path));
        if (!Has(*mine, name)) {
            if (there && *there == out->second) names.push_back(name);
        } else if (const auto copy = documents_.find(*path); there && !*there && copy != documents_.end()) {
            copy->second.base.reset();
            copy->second.file.Holds(std::nullopt);
        }
    }
    for (const std::vector<std::string>* const some : {&*mine, &std::as_const(index.sent)}) {
        for (const std::string& name : *some) {
            if (!Has(names, name) && !Has(*was, name) && wentIn(name)) names.push_back(name);
        }
    }
    if (auto text = detail::WithMember(*index.was, kind.member, ListText(names))) index.was = std::move(*text);
}

void Documents::TakeUp(SaveRequest draft) {
    const std::string path = draft.contentPath;
    if (disk_.IsScene(path) || documents_.contains(path)) return;
    const RecordKind* const kind = IndexOf(path);
    const FileVersion version = VersionOf(draft.document.text);
    // Already in the game's file, or without a change of its own: its save did not get to its end. Left there, it would
    // be another's once the file changes; if it cannot go, it is passed over all the same.
    const auto drop = [&] { static_cast<void>(workspace_.Drop(KeptKind::Draft, path)); };
    const auto there = VersionOfFile(project_->PathOf(path));
    if ((kind == nullptr || !draft.document.was) && ((there && *there == version) || version == draft.document.base)) return drop();
    auto content = FileContent::Read(draft.document.text, path);
    if (!content || (kind != nullptr && !draft.document.was)) {
        unread_.push_back({.path = path, .message = Phrase{"save.unread_draft", {{"file", workspace_.PathOf(KeptKind::Draft, path)}}}});
        return;
    }
    Document document{DataFile::New(std::move(*content), path), draft.document.base, std::move(draft.document.was), std::move(draft.document.gone)};
    document.draft = Draft{document.file.StepNumber(), version};
    if (kind != nullptr) {
        // By its names: one that takes out what was put in says what the file said at first.
        document.sent = NamesIn(draft.document.text, *kind).value_or(std::vector<std::string>());
        LookAtIndex(*kind, document);
        if (IsInFile(path, document)) return drop();
    }
    documents_.emplace(path, std::move(document));
}

Error Documents::LookedAgain(const std::string& path) {
    Look();
    return Error::Make(ErrorCode::ChangedOutside, "it was changed outside meanwhile, and has been read again: look at it first", path);
}

const RecordKind* Documents::IndexOf(const std::string_view path) const {
    const auto kind = std::ranges::find(project_->description.records, path, &RecordKind::index);
    return kind == project_->description.records.end() ? nullptr : &*kind;
}

std::vector<std::string> Documents::NamesOf(const RecordKind& kind, const Document& index) const {
    IndexEdit edit{kind.name, {}, NamesIn(index.was.value_or(std::string()), kind).value_or(std::vector<std::string>()),
                   NamesIn(index.file.Now()->Text(), kind).value_or(std::vector<std::string>())};
    const auto* const entries = disk_.Of(kind.name);
    if (entries == nullptr) return edit.mine;
    std::vector<std::string> theirs;
    for (const Entry& entry : *entries) theirs.push_back(entry.name);
    return detail::Merged(theirs, edit, false, [](const std::string&) { return true; });
}

bool Documents::IsInFile(const std::string& path, const Document& document) const {
    const RecordKind* const kind = IndexOf(path);
    if (kind != nullptr) return NamesIn(document.file.Now()->Text(), *kind) == NamesIn(*document.was, *kind);
    return VersionOf(document.file.Write()) == document.base;
}

bool Documents::IsTakenBack(const std::string& path, const Document& document) const {
    return document.isCopy && std::ranges::none_of(project_->description.records, [&](const RecordKind& kind) {
        const auto index = documents_.find(kind.index);
        const auto names = index == documents_.end() ? std::nullopt : NamesIn(index->second.file.Now()->Text(), kind);
        return names && Has(*names, NameIn(kind.index, path));
    });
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

Result<Documents::Document*> Documents::OpenOne(const std::string& path) {
    const bool isIndex = IndexOf(path) != nullptr;
    const auto open = documents_.find(path);
    // One that is changed here goes on; the save says when others have changed it too.
    if (open != documents_.end() && (isIndex || !IsInFile(path, open->second))) return &open->second;
    auto text = ReadText(project_->PathOf(path));
    if (!text) return Base::Err(std::move(text).error());
    const FileVersion version = VersionOf(*text);
    if (open != documents_.end()) return version == open->second.base ? Result<Document*>(&open->second) : Base::Err(LookedAgain(path));
    const auto draft = workspace_.Read(KeptKind::Draft, path);
    if (!draft) return Base::Err(draft.error()); // a save would write over it
    std::optional<std::string> was;
    if (isIndex) was = *text;
    auto file = DataFile::Read(std::move(*text), path);
    if (!file) return Base::Err(std::move(file).error());
    if (*draft && std::ranges::find(unread_, path, &Problem::path) != unread_.end()) {
        return Base::Err(Error::Make(ErrorCode::ReadFailed, "its draft cannot be read, and a save would write over it", workspace_.PathOf(KeptKind::Draft, path)));
    }
    // A place in it is one in what was shown.
    const Entry* const shown = all_.EntryAt(path);
    if (*draft || (!isIndex && (shown == nullptr || !shown->content || shown->content->Text() != file->Now()->Text()))) return Base::Err(LookedAgain(path));
    return &documents_.emplace(path, Document{std::move(*file), version, std::move(was)}).first->second;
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
    Derive();
    return {};
}

Result<void> Documents::Commit(const std::string& path, std::vector<Change> changes, const List& list, const Chances& chances) {
    auto document = OpenOne(path);
    if (!document) return Base::Err(std::move(document).error());
    for (std::size_t at = 0; at < chances.weights.size(); ++at) changes.push_back({list.WeightAt(at), std::to_string(chances.weights[at])});
    if (auto done = (*document)->file.Set(changes, {{list.place, chances}}); !done) return done;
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
    const auto index = OpenOne(kind.index);
    if (!index) return Base::Err(index.error());
    const auto listed = detail::RequireArray((*index)->file.Now()->Data(), kind.member, kind.index);
    if (!listed) return Base::Err(listed.error());
    // As it begins, with no step back to what it was copied from. Before the index, which names it.
    Document document{DataFile::New(made.Now(), path), {}};
    document.isCopy = true;
    // The draft of one of that name that was taken back is still one from here.
    if (const auto before = documents_.find(path); before != documents_.end() && before->second.draft) document.draft = Draft{std::nullopt, before->second.draft->version};
    documents_.insert_or_assign(path, std::move(document));
    const Change named{detail::JoinPlace(kind.member, listed->Size()), detail::Quoted(NameIn(kind.index, path))};
    if (auto done = Commit(kind.index, {named}); !done) return Base::Err(std::move(done).error());
    return path;
}

bool Documents::CanUndo(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() && open->second.file.CanUndo();
}

bool Documents::CanRedo(const std::string& path) const {
    const auto open = documents_.find(path);
    return open != documents_.end() && open->second.file.CanRedo();
}

bool Documents::Undo(const std::string& path) {
    if (!CanUndo(path)) return false;
    documents_.at(path).file.Undo();
    Derive();
    return true;
}

bool Documents::Redo(const std::string& path) {
    if (!CanRedo(path)) return false;
    documents_.at(path).file.Redo();
    Derive();
    return true;
}

std::vector<std::string> Documents::Unkept() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        const bool isKept = document.draft ? document.draft->step == document.file.StepNumber() : IsInFile(path, document);
        if (!isKept && !IsTakenBack(path, document)) paths.push_back(path);
    }
    return paths;
}

std::vector<std::string> Documents::Drafted() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        if (document.draft) paths.push_back(path);
    }
    return paths;
}

std::vector<Candidate> Documents::Changed() const {
    std::vector<Candidate> changed;
    for (const auto& [path, document] : documents_) {
        const RecordKind* const kind = IndexOf(path);
        if (kind == nullptr) {
            const auto there = VersionOfFile(project_->PathOf(path));
            std::string text = document.file.Write();
            if (!IsTakenBack(path, document) && (!there || *there != VersionOf(text))) changed.push_back({path, std::move(text)});
            continue;
        }
        auto text = ReadText(project_->PathOf(path));
        auto file = text ? DataFile::Read(std::move(*text), path) : Base::Err(std::move(text).error());
        if (!file) continue; // the game says so
        const std::uint64_t read = file->StepNumber();
        if (file->Set({kind->member, ListText(NamesOf(*kind, document))}) && file->StepNumber() != read) changed.push_back({path, file->Write()});
    }
    return changed;
}

Result<void> Documents::Save(const PendingSave::Plan plan, PendingSave::Ask ask, const PendingSave::Clock::time_point now) {
    if (saving_) return Base::Err(Error::Make(ErrorCode::Busy, "the save before this one goes on"));
    Look();
    leftOut_.clear();
    std::map<std::string, Taken, std::less<>> taken;
    std::vector<SaveRequest> requests;
    for (auto& [path, document] : documents_) {
        const auto there = workspace_.Read(KeptKind::Draft, path);
        const FileVersion kept = there && *there ? VersionOf((*there)->text) : FileVersion{};
        if (document.draft && (!there || kept != document.draft->version)) document.draft.reset();
        const bool isTakenBack = IsTakenBack(path, document);
        const bool isInFile = IsInFile(path, document);
        std::string text = document.file.Write();
        if (document.draft && (isTakenBack || isInFile || !document.draft->step)) {
            // Of no use any more; what it says is nowhere else but where it is in the file.
            if (isTakenBack || !document.draft->step) {
                if (auto aside = workspace_.Keep(KeptKind::SetAside, Workspace::OneMoreOf(path), **there); !aside) return aside;
            }
            if (auto dropped = workspace_.Drop(KeptKind::Draft, path); !dropped) return dropped;
            document.draft.reset();
        } else if (!isTakenBack && !isInFile && !document.draft && (!there || (kept && kept != VersionOf(text)))) {
            leftOut_.emplace(path, SaveOutcome{SaveState::ChangedOutside, {"save.other_draft", {}}, document.base});
            continue;
        }
        if (isTakenBack) continue;
        if (const RecordKind* const kind = IndexOf(path)) {
            const auto mine = NamesIn(text, *kind).value_or(std::vector<std::string>());
            document.sent = mine;
            const auto before = std::exchange(document.gone, {});
            for (const std::string& name : NamesIn(*document.was, *kind).value_or(std::vector<std::string>())) {
                const auto one = Has(mine, name) ? std::nullopt : Asset::ResolveReferencePath(path, name);
                if (!one) continue;
                const auto copy = documents_.find(*one);
                const auto known = before.find(*one);
                if (copy != documents_.end() && copy->second.base) document.gone.emplace(*one, *copy->second.base);
                else if (known != before.end()) document.gone.insert(*known);
            }
        }
        requests.push_back({path, {text, document.base, document.was, document.gone}, isInFile});
        taken.emplace(path, Taken{document.file.StepNumber(), std::move(text)});
    }
    auto save = PendingSave::Begin(project_, workspace_, requests, plan, std::move(ask), now);
    // Also when it stopped on the way: those that were written are from here.
    for (const SaveRequest& one : requests) {
        const auto there = one.isInFile ? Result<std::optional<Kept>>(std::nullopt) : workspace_.Read(KeptKind::Draft, one.contentPath);
        if (there && *there && (*there)->text == one.document.text) {
            documents_.at(one.contentPath).draft = Draft{taken.at(one.contentPath).step, VersionOf(one.document.text)};
        }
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
        Document& document = documents_.at(path);
        const auto outcome = outcomes->find(path);
        const SaveOutcome* const ended = outcome != outcomes->end() && outcome->second ? &*outcome->second : nullptr;
        if (const auto there = workspace_.Read(KeptKind::Draft, path); there && document.draft) {
            const bool isLeft = ended != nullptr && ended->left && *there && (*there)->text == ended->left->text;
            if (!*there) document.draft.reset();
            else if (isLeft) document.draft->version = VersionOf(ended->left->text);
        }
        if (ended == nullptr || ended->state != SaveState::Saved || IndexOf(path) != nullptr) continue;
        document.base = ended->base;
        document.file.Holds(std::move(took.text));
    }
    for (auto& [path, outcome] : leftOut_) outcomes->insert_or_assign(path, std::move(outcome));
    saving_.reset();
    taken_.clear();
    Look();
    return outcomes;
}

} // namespace editor::data
