#include "editor/data/Documents.hpp"

#include "IndexNames.hpp"
#include "editor/data/Batch.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <charconv>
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
    opened.ReadDisk();
    for (SaveRequest& one : Drafts(opened.disk_, opened.workspace_, &opened.unread_)) {
        const std::string& path = one.contentPath;
        const FileVersion version = VersionOf(one.document.text);
        const auto there = VersionOfFile(opened.project_->PathOf(path));
        // One that is in the file is what a save left that could not take it away.
        if (opened.disk_.IsScene(path) || (there && *there == version)) continue;
        auto content = FileContent::Read(one.document.text, path);
        if (!content || (opened.IndexOf(path) != nullptr && !one.document.was)) {
            opened.unread_.push_back({.path = path, .message = Phrase{"save.unread_draft", {{"file", opened.workspace_.PathOf(KeptKind::Draft, path)}}}});
            continue;
        }
        Document document{DataFile::New(std::move(*content), path), one.document.base, std::move(one.document.was)};
        document.draft = Drafted{document.file.StepNumber(), version};
        opened.documents_.emplace(path, std::move(document));
    }
    opened.Derive();
    return opened;
}

void Documents::ReadDisk() {
    disk_ = Records::Read(project_);
    auto catalogs = Asset::ReadContent(project_->content);
    catalogs_ = catalogs ? std::optional(std::move(*catalogs)) : std::nullopt;
    // One that says what the file said, when others have changed the file since, is only in the way of theirs.
    std::erase_if(documents_, [&](const auto& one) {
        const auto& [path, document] = one;
        if (IndexOf(path) != nullptr || !document.base || VersionOf(document.file.Write()) != document.base) return false;
        const auto there = VersionOfFile(project_->PathOf(path));
        return there && *there && *there != document.base;
    });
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

void Documents::Derive() {
    Records::Changes changes;
    for (const auto& [path, document] : documents_) {
        const RecordKind* const kind = IndexOf(path);
        auto content = document.file.Now();
        if (kind != nullptr) {
            const auto text = detail::WithMember(content->Text(), kind->member, ListText(NamesOf(*kind, document)));
            if (auto merged = text ? FileContent::Read(*text, path) : Base::Err(text.error())) content = std::move(*merged);
        }
        changes.emplace(path, std::move(content));
    }
    all_ = disk_.With(changes);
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

const Entry* Documents::EntryAt(const std::string_view path) const {
    for (const RecordKind& kind : project_->description.records) {
        const auto* const entries = all_.Of(kind.name);
        if (entries == nullptr) continue;
        if (const auto entry = std::ranges::find(*entries, path, &Entry::path); entry != entries->end()) return &*entry;
    }
    return nullptr;
}

Result<Documents::Document*> Documents::OpenOne(const std::string& path) {
    if (const auto open = documents_.find(path); open != documents_.end()) return &open->second;
    auto text = ReadText(project_->PathOf(path));
    if (!text) return Base::Err(std::move(text).error());
    const FileVersion version = VersionOf(*text);
    std::optional<std::string> was;
    if (IndexOf(path) != nullptr) was = *text;
    auto file = DataFile::Read(std::move(*text), path);
    if (!file) return Base::Err(std::move(file).error());
    return &documents_.emplace(path, Document{std::move(*file), version, std::move(was)}).first->second;
}

Result<Documents::List> Documents::ListAt(const std::string& path, const std::string_view place) const {
    const Entry* const entry = EntryAt(path);
    const Field* const field = entry != nullptr && entry->content ? FindField(entry->kind->fields, entry->content->Data(), place) : nullptr;
    if (field == nullptr || field->type != FieldType::List) return Base::Err(UnknownOne("the record has no such list", path + " " + std::string(place)));
    List list{std::string(place), field};
    if (const auto value = FindValue(entry->content->Data(), place)) {
        if (const auto rows = value->AsArray()) list.size = rows->Size();
        else return Base::Err(detail::Invalid("not a list: put it right first", std::string(place)));
        list.isThere = true;
    }
    if (field->chances.empty()) return list;
    const std::vector<Field>& shared = field->fields.front().fields;
    list.most = static_cast<std::uint64_t>(*std::ranges::find(shared, field->chances, &Field::name)->max); // there, or it is not read
    for (std::size_t at = 0; at < list.size; ++at) {
        const auto written = FindValue(entry->content->Data(), list.WeightAt(at));
        const auto weight = written ? written->AsUint64() : Json::JsonResult<std::uint64_t>(0);
        if (!weight || *weight == 0 || *weight > list.most) return Base::Err(detail::Invalid("not a weight: put it right first", list.WeightAt(at)));
        list.chances.weights.push_back(*weight);
    }
    if (const auto open = documents_.find(path); open != documents_.end()) {
        const auto set = open->second.chances.find({open->second.file.StepNumber(), list.place});
        if (set != open->second.chances.end() && set->second.weights == list.chances.weights) list.chances.scale = set->second.scale;
    }
    return list;
}

Result<std::pair<Documents::List, std::size_t>> Documents::RowAt(const std::string& path, const std::string_view row) const {
    const std::size_t open = row.rfind('[');
    std::size_t at = 0;
    if (open == std::string_view::npos || row.back() != ']' ||
        std::from_chars(row.data() + open + 1, row.data() + row.size(), at).ptr != row.data() + row.size() - 1) {
        return Base::Err(UnknownOne("not a row of a list, as pools[0].entries[2] is", std::string(row)));
    }
    auto list = ListAt(path, row.substr(0, open));
    if (!list) return Base::Err(std::move(list).error());
    if (at >= list->size) return Base::Err(UnknownOne("the list has no such row", std::string(row)));
    return std::pair(std::move(*list), at);
}

Result<void> Documents::Commit(const std::string& path, std::vector<Change> changes, const List* const list, const Chances* const chances) {
    auto document = OpenOne(path);
    if (!document) return Base::Err(std::move(document).error());
    Document& open = **document;
    if (chances != nullptr) {
        for (std::size_t at = 0; at < chances->weights.size(); ++at) changes.push_back({list->WeightAt(at), std::to_string(chances->weights[at])});
    }
    const std::uint64_t before = open.file.StepNumber();
    if (auto done = open.file.Set(changes); !done) return done;
    const std::uint64_t after = open.file.StepNumber();
    // Those of the other lists go on; one whose weights are others by now is not taken for it.
    std::map<std::string, Chances> known;
    for (const auto& [at, one] : open.chances) {
        if (at.first == before) known.insert_or_assign(at.second, one);
    }
    if (chances != nullptr) known.insert_or_assign(list->place, *chances);
    for (auto& [place, one] : known) open.chances.insert_or_assign({after, place}, std::move(one));
    Derive();
    return {};
}

Result<void> Documents::Set(const std::string& path, const std::string_view member, const std::string_view value) {
    const Entry* const entry = EntryAt(path);
    if (entry == nullptr || !entry->content) return Base::Err(UnknownOne("there is no such record", path));
    const Field* const field = FindField(entry->kind->fields, entry->content->Data(), member);
    if (field == nullptr) return Base::Err(UnknownOne("the record has no such field", std::string(member)));
    if (field->type == FieldType::Raw) return Base::Err(UnknownOne("the editor does not know what the field holds", std::string(member)));
    if (member == entry->kind->id) return Base::Err(UnknownOne("an id cannot be changed: others refer to it", std::string(member)));
    const auto given = Json::Parse(value);
    if (!given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), member)));
    const bool isNull = given->Root().GetKind() == Json::Kind::Null;
    return Commit(path, {{std::string(member), isNull ? std::nullopt : std::optional(std::string(value))}});
}

Result<std::string> Documents::AddRow(const std::string& path, const std::string_view place, std::optional<std::string> value, const double chance) {
    const auto list = ListAt(path, place);
    if (!list) return Base::Err(list.error());
    const Field& of = list->field->fields.front();
    if (of.type == FieldType::Raw) return Base::Err(UnknownOne("the editor does not know what the list holds", std::string(place)));
    if (!value) value = StartValue(of, all_.Lists(), all_.At());
    if (!value) return Base::Err(Cannot("a new one needs a value that is not in the description", std::string(place)));
    if (const auto given = Json::Parse(*value); !given) return Base::Err(detail::Invalid("not a JSON value", Base::CauseDetail(given.error(), place)));
    const std::string row = detail::JoinPlace(place, list->size);
    std::vector<Change> changes;
    if (list->isThere) changes.push_back({row, std::move(*value)});
    else changes.push_back({list->place, "[" + *value + "]"});
    std::optional<Chances> chances;
    // The first of all has all of the chance, whatever its weight.
    if (!list->chances.weights.empty()) {
        auto with = WithChance(list->chances, list->size, chance, list->most);
        if (!with) return Base::Err(Cannot("it cannot have that chance", Base::Describe(with.error())));
        chances = std::move(*with);
    }
    if (auto done = Commit(path, std::move(changes), &*list, chances ? &*chances : nullptr); !done) return Base::Err(std::move(done).error());
    return row;
}

Result<void> Documents::RemoveRow(const std::string& path, const std::string_view row, const std::optional<std::size_t> payer) {
    const auto found = RowAt(path, row);
    if (!found) return Base::Err(found.error());
    const auto& [list, at] = *found;
    if (payer && !list.IsPayerOf(at, *payer)) return Base::Err(UnknownOne("the list has no such other row", std::to_string(*payer)));
    std::optional<Chances> chances;
    if (list.chances.weights.size() > 1) chances = Without(list.chances, at, payer);
    return Commit(path, {{std::string(row), std::nullopt}}, &list, chances ? &*chances : nullptr);
}

Result<void> Documents::SetChance(const std::string& path, const std::string_view row, const double chance, const std::optional<std::size_t> payer) {
    const auto found = RowAt(path, row);
    if (!found) return Base::Err(found.error());
    const auto& [list, at] = *found;
    if (list.chances.weights.empty()) return Base::Err(UnknownOne("none of the list is picked by chance", list.place));
    if (payer && !list.IsPayerOf(at, *payer)) return Base::Err(UnknownOne("the list has no such other row", std::to_string(*payer)));
    const auto with = payer ? WithChanceFrom(list.chances, at, *payer, chance, list.most) : WithChance(list.chances, at, chance, list.most);
    if (!with) return Base::Err(Cannot("it cannot have that chance", Base::Describe(with.error())));
    return Commit(path, {}, &list, &*with);
}

std::optional<double> Documents::ChanceAt(const std::string& path, const std::string_view row) const {
    const auto found = RowAt(path, row);
    if (!found || found->first.chances.weights.empty()) return std::nullopt;
    return ChanceOf(found->first.chances, found->second);
}

Result<std::string> Documents::Copy(const Entry& from, const std::string_view id) {
    const RecordKind& kind = *from.kind;
    if (kind.newFile.empty()) return Base::Err(Cannot("the game takes no new ones of this kind", kind.name));
    const auto idField = std::ranges::find(kind.fields, kind.id, &Field::name);
    const auto given = Json::Parse(detail::Quoted(id));
    if (!given || !CheckValue(*idField, given->Root(), all_.Lists()).empty()) return Base::Err(Cannot("not an id: a to z, 0 to 9 and _", std::string(id)));
    std::string path = WithId(kind.newFile, id);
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
    const auto names = NamesIn((*index)->file.Now()->Text(), kind);
    if (!names) return Base::Err(detail::Invalid("the index cannot be read", kind.index));
    // As it begins, with no step back to what it was copied from. Before the index, which names it.
    Document document{DataFile::New(made.Now(), path), {}};
    document.isCopy = true;
    // The draft of one of that name that was taken back is still one from here.
    if (const auto before = documents_.find(path); before != documents_.end() && before->second.draft) document.draft = Drafted{0, before->second.draft->version};
    documents_.insert_or_assign(path, std::move(document));
    const Change listed{detail::JoinPlace(kind.member, names->size()), detail::Quoted(NameIn(kind.index, path))};
    if (auto done = Commit(kind.index, {listed}); !done) return Base::Err(std::move(done).error());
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

bool Documents::IsTakenBack(const std::string& path) const { return documents_.at(path).isCopy && EntryAt(path) == nullptr; }

std::vector<std::string> Documents::Unkept() const {
    std::vector<std::string> paths;
    for (const auto& [path, document] : documents_) {
        const bool isKept = document.draft ? document.draft->step == document.file.StepNumber() : !document.file.Unsaved();
        if (!isKept && !IsTakenBack(path)) paths.push_back(path);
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
            if (!IsTakenBack(path) && (!there || *there != VersionOf(text))) changed.push_back({path, std::move(text)});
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
    std::map<std::string, Taken, std::less<>> taken;
    std::vector<SaveRequest> requests;
    std::vector<std::pair<std::string, bool>> done; // the drafts from here that are of no use any more, and whether to set them aside
    for (const auto& [path, document] : documents_) {
        const RecordKind* const kind = IndexOf(path);
        std::string text = document.file.Write();
        const auto draft = workspace_.Read(KeptKind::Draft, path);
        const FileVersion kept = draft && *draft ? VersionOf((*draft)->text) : FileVersion{};
        const bool isMine = kept && document.draft && document.draft->version == kept;
        if (IsTakenBack(path)) {
            if (isMine) done.emplace_back(path, true);
            // For what goes from the game: as it was here.
            if (document.base) requests.push_back({path, {std::move(text), document.base}, true});
            continue;
        }
        const bool isInFile = kind != nullptr ? NamesIn(text, *kind) == NamesIn(*document.was, *kind) : VersionOf(text) == document.base;
        if (isInFile) {
            if (isMine) done.emplace_back(path, false);
        } else if (kept && !isMine && kept != document.base && kept != VersionOf(text)) {
            return Base::Err(Error::Make(ErrorCode::ChangedOutside, "another draft of the file has been kept meanwhile", workspace_.PathOf(KeptKind::Draft, path)));
        }
        requests.push_back({path, {text, document.base, document.was}, isInFile});
        taken.emplace(path, Taken{document.file.StepNumber(), std::move(text)});
    }
    for (const auto& [path, aside] : done) {
        const auto draft = workspace_.Read(KeptKind::Draft, path);
        if (aside && draft && *draft) {
            if (auto kept = workspace_.Keep(KeptKind::SetAside, Workspace::OneMoreOf(path), **draft); !kept) return kept;
        }
        if (auto dropped = workspace_.Drop(KeptKind::Draft, path); !dropped) return dropped;
        documents_.at(path).draft.reset();
    }
    auto save = PendingSave::Begin(project_, workspace_, requests, plan, std::move(ask), now);
    if (!save) return Base::Err(std::move(save).error());
    for (const SaveRequest& one : requests) {
        if (!one.isInFile) documents_.at(one.contentPath).draft = Drafted{taken.at(one.contentPath).step, VersionOf(one.document.text)};
    }
    saving_ = std::move(*save);
    taken_ = std::move(taken);
    return {};
}

std::optional<PendingSave::Outcomes> Documents::PollSave(const PendingSave::Clock::time_point now) {
    if (!saving_) return std::nullopt;
    auto outcomes = saving_->Poll(now);
    if (!outcomes) return std::nullopt;
    for (auto& [path, document] : documents_) {
        const auto outcome = outcomes->find(path);
        const auto took = taken_.find(path);
        if (outcome == outcomes->end()) {
            if (took != taken_.end()) document.file.Saved(took->second.step, std::move(took->second.text)); // it was in the file
            continue;
        }
        if (!outcome->second) continue; // the draft has it
        const SaveOutcome& ended = *outcome->second;
        if (took == taken_.end()) {
            // The file is gone: brought again, all of it is to be written.
            if (ended.state == SaveState::Saved) {
                document.base.reset();
                document.file.Gone();
            }
            continue;
        }
        if (ended.state == SaveState::Saved) {
            document.base = ended.base;
            if (document.was) document.was = took->second.text; // what others put in is not something taken out here
            document.file.Saved(took->second.step, std::move(took->second.text));
            document.draft.reset();
        } else if (ended.left && document.was) {
            // What went in is not to be put in again, and what others did meanwhile is theirs.
            const RecordKind& kind = *IndexOf(path);
            const auto were = NamesIn(*document.was, kind).value_or(std::vector<std::string>());
            const auto mine = NamesIn(took->second.text, kind).value_or(std::vector<std::string>());
            auto names = NamesIn(ended.left->was.value_or(std::string()), kind).value_or(std::vector<std::string>());
            std::erase_if(names, [&](const std::string& name) { return !Has(were, name) && !Has(mine, name); });
            if (auto text = detail::WithMember(*document.was, kind.member, ListText(names))) document.was = std::move(*text);
            document.base = ended.base;
            document.draft->version = VersionOf(ended.left->text);
        }
    }
    saving_.reset();
    taken_.clear();
    ReadDisk();
    Derive();
    return outcomes;
}

} // namespace editor::data
