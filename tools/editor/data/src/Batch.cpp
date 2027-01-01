#include "editor/data/Batch.hpp"

#include "editor/data/DataFile.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <iterator>
#include <map>

namespace editor::data {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

bool Has(const std::vector<std::string>& all, const std::string& one) { return std::ranges::find(all, one) != all.end(); }

// The group or the row a member is in: "pools[0].entries[2]" of "pools[0].entries[2].rounds"; empty at the top.
std::string Around(const std::string& member) {
    const std::size_t dot = member.rfind('.');
    return dot == std::string::npos ? std::string() : member.substr(0, dot);
}

// now with what is not wanted gone and what is new put in, each after the one it follows there, but for those that stay.
template <class Goes>
std::vector<std::string> Merged(const std::vector<std::string>& now, const std::vector<std::string>& wanted, const bool onlyAdds, const Goes& goes) {
    std::vector<std::string> merged = now;
    std::erase_if(merged, [&](const std::string& name) { return !onlyAdds && !Has(wanted, name) && goes(name); });
    auto after = merged.begin();
    for (const std::string& name : wanted) {
        if (const auto there = std::ranges::find(merged, name); there != merged.end()) after = std::next(there);
        else if (goes(name)) after = std::next(merged.insert(after, name));
    }
    return merged;
}

// The names in their order, but for those that come before what they refer to. Those in a circle come last, as they were.
std::vector<std::string> ReferencedBefore(std::vector<std::string> names, const std::map<std::string, std::set<std::string>>& refers) {
    std::vector<std::string> sorted;
    while (!names.empty()) {
        const auto waits = [&](const std::string& name) {
            const auto& others = refers.at(name);
            return std::ranges::any_of(names, [&](const std::string& other) { return other != name && others.contains(other); });
        };
        const auto next = std::ranges::find_if_not(names, waits);
        const auto taken = next == names.end() ? names.begin() : next;
        sorted.push_back(std::move(*taken));
        names.erase(taken);
    }
    return sorted;
}

std::string ListText(const std::vector<std::string>& names) {
    std::string text;
    for (const std::string& name : names) text += (text.empty() ? "[" : ", ") + detail::Quoted(name);
    return text.empty() ? "[]" : text + "]";
}

void NoteReferences(const std::vector<Field>& fields, std::set<std::string>& lists) {
    for (const Field& field : fields) {
        if (field.type == FieldType::Reference) lists.insert(field.list);
        NoteReferences(field.fields, lists);
        for (const Case& one : field.cases) NoteReferences(one.fields, lists);
    }
}

// The kinds, each after those it refers to; of those that refer to each other the description's order.
std::vector<const RecordKind*> ReferencedFirst(const std::vector<RecordKind>& kinds) {
    std::vector<const RecordKind*> ordered;
    std::set<std::string> seen;
    const auto add = [&](const auto& self, const RecordKind& kind) -> void {
        if (!seen.insert(kind.name).second) return;
        std::set<std::string> lists;
        NoteReferences(kind.fields, lists);
        for (const RecordKind& other : kinds) {
            if (lists.contains(other.name)) self(self, other);
        }
        ordered.push_back(&kind);
    };
    for (const RecordKind& kind : kinds) add(add, kind);
    return ordered;
}

bool IsRegistered(const Asset::Content& catalogs, const std::string& path) {
    return std::ranges::any_of(catalogs.catalogs, [&](const Asset::Catalog& catalog) {
        return std::ranges::find(catalog.assets, path, &Asset::CatalogEntry::path) != catalog.assets.end();
    });
}

} // namespace

Problems Unregistered(const Records& all, const Asset::Content& catalogs) {
    Problems problems;
    for (const RecordKind& kind : all.Kinds().records) {
        const std::vector<Entry>* const entries = all.Of(kind.name);
        if (entries == nullptr) continue;
        for (const Entry& entry : *entries) {
            if (!IsRegistered(catalogs, entry.path)) problems.push_back({.path = entry.path, .message = Phrase{"batch.unregistered", {}}});
        }
    }
    return problems;
}

Batch::Batch(Records now, std::optional<Asset::Content> catalogs, std::vector<Part> parts, std::vector<IndexEdit> indexes)
    : now_(std::move(now)), with_(now_), whole_(now_), catalogs_(std::move(catalogs)), indexes_(std::move(indexes)) {
    Reasons reasons;
    for (Part& part : parts) {
        std::shared_ptr<const FileContent> content;
        if (part.text) {
            auto read = FileContent::Read(*part.text, part.path);
            if (read) content = std::move(*read);
            else reasons[part.path] = {part.path, {"save.draft_errors", {}},
                                       {{.path = part.path, .message = Phrase{"records.unread", {{"file", part.path}}},
                                         .detail = Base::Describe(read.error())}}};
        }
        if (part.changedOutside) reasons[part.path] = {part.path, {"save.open_again", {}}, {}, HeldFor::ChangedOutside};
        moving_.push_back({std::move(part), std::move(content)});
    }
    for (const IndexEdit& edit : indexes_) {
        const RecordKind* const kind = now_.Kinds().FindRecord(edit.kind);
        if (edit.changedOutside && kind != nullptr) reasons[kind->index] = {kind->index, {"save.open_again", {}}, {}, HeldFor::ChangedOutside};
    }
    whole_ = now_.With(ChangesOf(Indexes({})));
    static_cast<void>(Hold(std::move(reasons)));
    Settle();
}

std::set<std::string> Batch::HeldPaths() const {
    std::set<std::string> paths;
    for (const HeldPart& one : held_) paths.insert(one.path);
    return paths;
}

Records::Changes Batch::ChangesOf(const std::vector<Candidate>& indexes) const {
    Records::Changes changes;
    for (const Moving& one : moving_) changes.insert_or_assign(one.part.path, one.content);
    for (const Candidate& index : indexes) {
        if (auto content = FileContent::Read(index.text, index.path)) changes.insert_or_assign(index.path, std::move(*content));
    }
    return changes;
}

std::vector<Candidate> Batch::Indexes(const std::set<std::string>& without, const bool onlyAdds) const {
    std::vector<Candidate> changed;
    for (const IndexEdit& edit : indexes_) {
        const RecordKind* const kind = now_.Kinds().FindRecord(edit.kind);
        const std::vector<Entry>* const entries = now_.Of(edit.kind);
        if (kind == nullptr || entries == nullptr || without.contains(kind->index)) continue;
        auto file = DataFile::Read(edit.text, kind->index);
        if (!file) continue;
        std::vector<std::string> now;
        for (const Entry& entry : *entries) now.push_back(entry.name);
        const auto pathOf = [&](const std::string& name) { return Asset::ResolveReferencePath(kind->index, name).value_or(std::string()); };
        auto merged = Merged(now, edit.names, onlyAdds, [&](const std::string& name) { return !without.contains(pathOf(name)); });
        if (kind->referencedFirst) {
            std::map<std::string, std::set<std::string>> refers;
            for (const std::string& name : merged) {
                const std::string path = pathOf(name);
                const bool moves = Moves(path); // not one that is held
                // While the first round goes on what is there may be either.
                std::vector<std::string> named = moves ? whole_.NamedIn(path, {}, "") : std::vector<std::string>();
                if (!moves || onlyAdds) std::ranges::copy(now_.NamedIn(path, {}, ""), std::back_inserter(named));
                std::set<std::string>& others = refers[name];
                std::ranges::copy_if(merged, std::inserter(others, others.end()), [&](const std::string& other) { return Has(named, pathOf(other)); });
            }
            merged = ReferencedBefore(std::move(merged), refers);
        }
        if (merged == now || !file->Set({kind->member, ListText(merged)})) continue;
        changed.push_back({kind->index, file->Write()});
    }
    return changed;
}

bool Batch::Moves(const std::string& path) const {
    return std::ranges::any_of(moving_, [&](const Moving& one) { return one.part.path == path; });
}

std::optional<std::string> Batch::AfterOf(const std::string& index) const {
    const auto edit = std::ranges::find_if(indexes_, [&](const IndexEdit& one) {
        const RecordKind* const kind = now_.Kinds().FindRecord(one.kind);
        return kind != nullptr && kind->index == index && now_.Of(one.kind) != nullptr;
    });
    if (edit == indexes_.end()) return std::nullopt;
    const std::vector<Candidate> indexes = Indexes(HeldPaths());
    const auto one = std::ranges::find(indexes, index, &Candidate::path);
    return one == indexes.end() ? edit->text : one->text;
}

std::vector<Candidate> Batch::Going() const {
    std::vector<Candidate> going = Indexes(HeldPaths());
    for (const Moving& one : moving_) {
        if (one.part.text) going.push_back({one.part.path, *one.part.text});
    }
    return going;
}

const Entry* Batch::ListedIn(const Records& all, const std::string& path) const {
    for (const RecordKind& kind : all.Kinds().records) {
        const std::vector<Entry>* const entries = all.Of(kind.name);
        if (entries == nullptr) continue;
        if (const auto entry = std::ranges::find(*entries, path, &Entry::path); entry != entries->end()) return &*entry;
    }
    return nullptr;
}

std::vector<asset_builder::RegistrationRequest> Batch::Requests() const {
    std::vector<asset_builder::RegistrationRequest> requests;
    for (const Moving& one : moving_) {
        if (const auto id = catalogs_ && one.part.text ? SoundingId(one.part.path) : std::nullopt; id && !IsRegistered(*catalogs_, one.part.path)) {
            requests.push_back({.id = *id, .type = "text", .path = one.part.path});
        }
        const Entry* const entry = catalogs_ && one.part.text ? ListedIn(with_, one.part.path) : nullptr;
        if (entry == nullptr || entry->kind->registerId.empty() || IsRegistered(*catalogs_, entry->path)) continue;
        requests.push_back({.id = WithId(entry->kind->registerId, entry->id), .type = entry->kind->registerType, .path = entry->path});
    }
    return requests;
}

void Batch::CheckRegistrations(Reasons& reasons) const {
    if (!catalogs_) {
        for (const Moving& one : moving_) {
            if (one.part.text && (ListedIn(now_, one.part.path) != nullptr || with_.IsScene(one.part.path))) continue;
            reasons.try_emplace(one.part.path, HeldPart{one.part.path, {"save.draft_not_registered", {}}, {{.path = one.part.path, .message = Phrase{"batch.no_catalog", {}}}}});
        }
        return;
    }
    Asset::Content planned = *catalogs_;
    for (const asset_builder::RegistrationRequest& request : Requests()) {
        auto plan = asset_builder::PlanCatalogEdits(planned, std::span(&request, 1));
        // An id that is there already is another file's.
        if (plan && !plan->registrations.front().previousPath) {
            planned = std::move(plan->planned);
            continue;
        }
        Problem problem{.path = request.path, .message = Phrase{"batch.cannot_register", {{"id", request.id}}}};
        if (!plan) problem.detail = Base::Describe(plan.error());
        reasons.try_emplace(request.path, HeldPart{request.path, {"save.draft_not_registered", {}}, {std::move(problem)}});
    }
}

std::vector<Part> Batch::Writes() const {
    std::vector<Part> writes;
    const auto write = [&](const std::string& path, const std::string& text) { writes.push_back({path, text}); };
    const auto catalogs = [&](const Asset::Content& from, const std::vector<asset_builder::RegistrationRequest>& requests,
                              const std::vector<std::string>& removals) {
        auto plan = asset_builder::PlanCatalogEdits(from, requests, removals);
        GYO_ASSERT(plan.has_value()); // each was planned before it was let through
        for (const asset_builder::CatalogEdit& edit : plan->edits) write(edit.contentPath, edit.text);
        return std::move(plan->planned);
    };
    const auto indexOf = [](const std::vector<Candidate>& indexes, const RecordKind& kind) {
        const auto found = std::ranges::find(indexes, kind.index, &Candidate::path);
        return found == indexes.end() ? nullptr : &*found;
    };
    const auto kinds = ReferencedFirst(now_.Kinds().records);
    const std::vector<Candidate> grown = Indexes(HeldPaths(), true);
    const std::vector<Candidate> whole = Indexes(HeldPaths());

    std::set<std::string> written;
    for (const Moving& one : moving_) {
        const bool isNew = SoundingId(one.part.path) ? !IsRegistered(*catalogs_, one.part.path)
                                                     : ListedIn(now_, one.part.path) == nullptr && ListedIn(with_, one.part.path) != nullptr;
        if (!one.part.text || !isNew) continue;
        write(one.part.path, *one.part.text);
        written.insert(one.part.path);
    }
    const Asset::Content registered = catalogs(catalogs_.value_or(Asset::Content{}), Requests(), {});
    for (const RecordKind* const kind : kinds) {
        if (const Candidate* const index = indexOf(grown, *kind)) write(index->path, index->text);
        const std::vector<Entry>* const entries = with_.Of(kind->name);
        if (entries == nullptr) continue;
        for (const Entry& entry : *entries) {
            const auto one = std::ranges::find_if(moving_, [&](const Moving& moving) { return moving.part.path == entry.path; });
            if (one == moving_.end() || !one->part.text || !written.insert(entry.path).second) continue;
            write(entry.path, *one->part.text);
        }
    }
    for (const Moving& one : moving_) { // the scenes
        if (one.part.text && !written.contains(one.part.path)) write(one.part.path, *one.part.text);
    }

    for (auto kind = kinds.rbegin(); kind != kinds.rend(); ++kind) {
        const Candidate* const before = indexOf(grown, **kind);
        const Candidate* const index = indexOf(whole, **kind);
        if (index != nullptr && (before == nullptr || before->text != index->text)) write(index->path, index->text);
    }
    std::vector<std::string> removals;
    // Whatever its id: an entry of a file that is not there keeps the game from being put together.
    for (const Asset::Catalog& catalog : registered.catalogs) {
        for (const Asset::CatalogEntry& asset : catalog.assets) {
            if (std::ranges::any_of(moving_, [&](const Moving& one) { return !one.part.text && one.part.path == asset.path; })) removals.push_back(asset.id.Text());
        }
    }
    static_cast<void>(catalogs(registered, {}, removals));
    for (const Moving& one : moving_) {
        if (!one.part.text) writes.push_back(one.part);
    }
    return writes;
}

Problems Batch::ErrorsIn(const Records& all, const Moving& moving) {
    if (!moving.content) return {};
    Problems errors = all.WrongInScene(moving.part.path);
    std::ranges::copy(all.Wrong(), std::back_inserter(errors));
    std::erase_if(errors, [&](const Problem& one) { return one.path != moving.part.path || one.severity != Severity::Error; });
    return errors;
}

std::optional<std::string> Batch::WaitsFor(const Problems& errors) const {
    const std::set<std::string> held = HeldPaths();
    std::optional<std::string> waited;
    for (const Problem& problem : errors) {
        const auto named = whole_.NamedIn(problem.path, problem.object, problem.member);
        const auto one = std::ranges::find_if(named, [&](const std::string& path) { return held.contains(path); });
        if (one == named.end()) return std::nullopt;
        if (!waited) waited = *one;
    }
    return waited;
}

std::set<std::string> Batch::Blamed(const Problem& problem) const {
    const auto goes = [&](const std::string& path) {
        return std::ranges::any_of(moving_, [&](const Moving& one) { return !one.part.text && one.part.path == path; });
    };
    // Two files that do not go together say which the other is.
    if (const auto* phrase = std::get_if<Phrase>(&problem.message)) {
        for (const auto& [name, value] : phrase->values) {
            if (name == "file" && Moves(value)) return {value};
        }
    }
    // By the disk's files as well: what is to go is referred to only there.
    const auto from = [&](const std::string& under, const std::optional<std::uint64_t> object) {
        std::vector<std::string> open = now_.NamedIn(problem.path, object, under);
        std::ranges::copy(with_.NamedIn(problem.path, object, under), std::back_inserter(open));
        std::set<std::string> seen;
        std::set<std::string> blamed;
        while (!open.empty()) {
            const std::string path = std::move(open.back());
            open.pop_back();
            if (!seen.insert(path).second) continue;
            if (Moves(path)) blamed.insert(path);
            if (goes(path)) continue; // that it is not there is what is wrong, not what it had in it
            for (const Records* const all : {&now_, &with_}) std::ranges::copy(all->NamedIn(path, {}, ""), std::back_inserter(open));
        }
        return blamed;
    };
    auto blamed = from(Around(problem.member), problem.object);
    if (blamed.empty()) blamed = from("", problem.object);
    if (blamed.empty()) {
        for (const Moving& one : moving_) blamed.insert(one.part.path);
    }
    return blamed;
}

void Batch::Outside(const Problems& problems, const std::set<Place>& before, Reasons& reasons) const {
    const std::vector<Candidate> indexes = Indexes(HeldPaths());
    for (const Problem& problem : problems) {
        const bool isPart = std::ranges::any_of(moving_, [&](const Moving& one) { return one.part.text && one.part.path == problem.path; });
        if (problem.severity != Severity::Error || problem.path.empty() || isPart || before.contains({problem.path, problem.object})) continue;
        if (std::ranges::find(indexes, problem.path, &Candidate::path) != indexes.end()) {
            reasons.try_emplace(problem.path, HeldPart{problem.path, {"save.draft_errors", {}}, {}}).first->second.problems.push_back(problem);
            continue;
        }
        for (const std::string& path : Blamed(problem)) {
            HeldPart& held = reasons.try_emplace(path, HeldPart{path, {"save.draft_breaks", {{"path", problem.path}}}, {}, HeldFor::Others}).first->second;
            if (held.reason == HeldFor::Others) held.problems.push_back(problem);
        }
    }
}

bool Batch::Hold(Reasons reasons) {
    // A clip's sound is in three files. Any of them alone is a sound that is not heard, or a game that does not start.
    Reasons with;
    for (const auto& [path, held] : reasons) {
        const auto files = now_.Kinds().SoundingWith(path);
        for (const Moving& one : moving_) {
            if (files && files->Has(one.part.path)) with.try_emplace(one.part.path, HeldPart{one.part.path, {"save.draft_waits", {{"file", path}}}, {}});
        }
    }
    reasons.merge(with);
    DropHeld(reasons);
    std::erase_if(moving_, [&](const Moving& one) { return reasons.contains(one.part.path); });
    const bool any = !reasons.empty();
    for (auto& [path, held] : reasons) held_.push_back(std::move(held));
    return any;
}

void Batch::DropHeld(Reasons& reasons) const {
    const std::set<std::string> already = HeldPaths();
    std::erase_if(reasons, [&](const auto& one) { return already.contains(one.first); });
}

void Batch::CheckIndexes(Reasons& reasons) const {
    for (const IndexEdit& edit : indexes_) {
        const RecordKind* const kind = now_.Kinds().FindRecord(edit.kind);
        if (kind == nullptr) continue;
        const std::vector<Entry>* const entries = with_.Of(edit.kind);
        if (entries == nullptr) {
            reasons.try_emplace(kind->index, HeldPart{kind->index, {"save.draft_not_reached", {{"path", kind->index}}}, {}});
            continue;
        }
        // What was put in without its file, as when the draft of that one is gone.
        for (const Entry& entry : *entries) {
            if (entry.content || ListedIn(now_, entry.path) != nullptr) continue;
            reasons.try_emplace(entry.path, HeldPart{entry.path, {"save.draft_errors", {}},
                                                     {{.path = entry.path, .message = Phrase{"records.not_there", {{"file", entry.path}}}}}});
        }
    }
    for (const Moving& one : moving_) {
        const auto edit = std::ranges::find_if(indexes_, [&](const IndexEdit& index) {
            const RecordKind* const kind = now_.Kinds().FindRecord(index.kind);
            const auto isIt = [&](const std::string& name) { return Asset::ResolveReferencePath(kind->index, name) == one.part.path; };
            const Entry* const before = ListedIn(now_, one.part.path);
            return kind != nullptr && (std::ranges::any_of(index.names, isIt) || (before != nullptr && before->kind == kind));
        });
        const bool isListed = ListedIn(with_, one.part.path) != nullptr;
        if (one.part.text ? isListed || with_.IsScene(one.part.path) || with_.Kinds().IsAssetFile(one.part.path) : !isListed) continue;
        // Its index stays as it is, or does not say what this one is.
        Phrase why = edit == indexes_.end() ? Phrase{"save.draft_unlisted", {}}
                                            : Phrase{"save.draft_waits", {{"file", now_.Kinds().FindRecord(edit->kind)->index}}};
        reasons.try_emplace(one.part.path, HeldPart{one.part.path, std::move(why), {}});
    }
}

std::optional<std::string> Batch::SoundingId(const std::string& path) const {
    const auto files = now_.Kinds().SoundingWith(path);
    if (!files || path == files->from) return std::nullopt;
    return path == files->markers.path ? files->markers.id : files->sounds.id;
}

void Batch::CheckSounding(Reasons& reasons) const {
    const auto hold = [&](const std::string& path, Phrase why) { reasons.try_emplace(path, HeldPart{path, std::move(why), {}}); };
    const auto waitsFor = [](const std::string& path) { return Phrase{"save.draft_waits", {{"file", path}}}; };
    const auto isNew = [&](const std::string& path) { return catalogs_ && !IsRegistered(*catalogs_, path); };
    for (const Moving& one : moving_) {
        const std::string& path = one.part.path;
        const auto files = one.content ? now_.Kinds().SoundingWith(path) : std::nullopt;
        if (!files) continue;
        const std::string* const markers = &files->kind->markersMember;
        const std::string* const sounds = &files->kind->soundsMember;
        if (path != files->from) {
            // A new one that nothing names is in the game and not heard.
            const auto from = std::ranges::find_if(moving_, [&](const Moving& moving) { return moving.part.path == files->from; });
            const bool isNamed = from != moving_.end() && from->content && from->content->Data().Find(path == files->markers.path ? *markers : *sounds);
            if (isNew(path) && !isNamed) hold(path, waitsFor(files->from));
            continue;
        }
        // Nobody checks this one: the two members alone may be another, each naming the set's own file, and one that is there.
        const auto others = [&](const FileContent& file) {
            std::map<std::string, std::string> members;
            for (const auto member : file.Data()) {
                if (member.key != *markers && member.key != *sounds) members.emplace(member.key, detail::TextOf(member.value));
            }
            return members;
        };
        const auto before = FileContent::Read(one.part.there.value_or(""), path);
        bool isRight = before && others(**before) == others(*one.content);
        for (const auto& [member, place] : {std::pair{markers, &files->markers}, std::pair{sounds, &files->sounds}}) {
            const auto named = one.content->Data().Find(*member);
            if (!named) continue;
            const auto id = named->AsString();
            isRight = isRight && id && *id == place->id;
            if (isRight && isNew(place->path) && !Moves(place->path)) hold(path, waitsFor(place->path));
        }
        if (!isRight) hold(path, {"save.draft_more_than_sounds", {}});
    }
}

void Batch::CheckRemovals(Reasons& reasons) const {
    const auto isOf = [](const std::vector<Use>& uses, const std::string& path) { return std::ranges::find(uses, path, &Use::path) != uses.end(); };
    for (const Moving& one : moving_) {
        const Entry* const entry = one.part.text ? nullptr : ListedIn(now_, one.part.path);
        if (entry == nullptr) continue;
        std::vector<Use> uses = with_.UsesOf(*entry);
        std::erase_if(uses, [&, before = now_.UsesOf(*entry)](const Use& use) { return !isOf(before, use.path); });
        if (uses.empty()) continue;
        // One that has it no more in its draft is only waited for: something else keeps that draft here.
        const auto used = std::ranges::find_if(uses, [&, given = whole_.UsesOf(*entry)](const Use& use) { return isOf(given, use.path); });
        Phrase why = used == uses.end() ? Phrase{"save.draft_waits", {{"file", uses.front().path}}}
                                        : Phrase{"save.draft_used", {{"place", used->path + (used->object ? " " + std::to_string(*used->object) : "")}}};
        Problems problems;
        for (const Use& use : uses) {
            problems.push_back({.path = use.path, .object = use.object, .member = use.member, .message = Phrase{"batch.uses", {{"id", entry->id}}}});
        }
        reasons.emplace(entry->path, HeldPart{entry->path, std::move(why), std::move(problems), HeldFor::Others});
    }
}

void Batch::Settle() {
    std::set<Place> before;
    for (const Problem& problem : now_.Wrong()) {
        if (problem.severity == Severity::Error) before.insert({problem.path, problem.object});
    }
    Reasons reasons;
    do {
        reasons.clear();
        with_ = now_.With(ChangesOf(Indexes(HeldPaths())));
        CheckRemovals(reasons);
        if (!reasons.empty()) continue; // what refers to one that stays by now is not wrong
        for (const Moving& one : moving_) {
            Problems errors = ErrorsIn(with_, one);
            if (errors.empty()) continue;
            const auto waited = WaitsFor(errors);
            Phrase why = waited ? Phrase{"save.draft_waits", {{"file", *waited}}} : Phrase{"save.draft_errors", {}};
            reasons.emplace(one.part.path, HeldPart{one.part.path, std::move(why), std::move(errors)});
        }
        CheckIndexes(reasons);
        CheckSounding(reasons);
        CheckRegistrations(reasons);
        DropHeld(reasons);
        // What an index says of a file that stays by now is nobody else's.
        if (reasons.empty()) Outside(with_.Wrong(), before, reasons);
    } while (Hold(std::move(reasons)));
}

bool Batch::Judge(const CheckAnswer& disk, const CheckAnswer& going) {
    std::set<Place> before;
    for (const Problem& problem : disk.problems) {
        if (problem.severity == Severity::Error) before.insert({problem.path, problem.object});
    }
    for (const CheckAnswer::Unread& unread : disk.unread) before.insert({unread.path, unread.object});
    Reasons reasons;
    Reasons unknown; // it may be read once what is wrong stays: asked again then, and held when that is all there is
    for (const Candidate& one : Going()) {
        const std::string& path = one.path;
        Problems errors = going.problems;
        std::erase_if(errors, [&](const Problem& problem) { return problem.path != path; });
        if (HasErrorIn(errors, path)) {
            reasons.emplace(path, HeldPart{path, {"save.draft_errors", {}}, std::move(errors)});
            continue;
        }
        const auto unread = std::ranges::find(going.unread, path, &CheckAnswer::Unread::path);
        if (unread == going.unread.end() && going.Checked(path)) continue;
        // The game has nothing to say of what it does not read here; its data still needs a place that uses it.
        if (Has(going.unlisted, path) && now_.Kinds().IsAssetFile(path)) continue;
        // A game that does not say because of which file: the first with something wrong.
        const auto other = std::ranges::find_if(going.problems, [](const Problem& problem) { return !problem.path.empty(); });
        Phrase why{"save.draft_not_reached_unknown", {}};
        if (unread != going.unread.end()) why = {"save.draft_not_reached", {{"path", unread->because}}};
        else if (Has(going.unlisted, path)) why = {"save.draft_unlisted", {}};
        else if (other != going.problems.end()) why = {"save.draft_not_reached", {{"path", other->path}}};
        (Has(going.unlisted, path) ? reasons : unknown).emplace(path, HeldPart{path, std::move(why), {}});
    }
    // A file the game could read to its end before and cannot now is as one with something wrong.
    Problems outside = going.problems;
    for (const CheckAnswer::Unread& unread : going.unread) {
        outside.push_back({.path = unread.path, .object = unread.object, .message = Phrase{"batch.not_reached", {{"file", unread.because}}}});
    }
    std::erase_if(outside, [&](const Problem& one) { return reasons.contains(one.path) || unknown.contains(one.path); }); // said already
    Outside(outside, before, reasons);
    if (reasons.empty()) reasons = std::move(unknown);
    if (!Hold(std::move(reasons))) return false;
    Settle();
    return true;
}

void Batch::HoldAll(const Phrase& why) {
    Reasons reasons;
    for (const Moving& one : moving_) reasons.emplace(one.part.path, HeldPart{one.part.path, why, {}});
    for (const Candidate& index : Indexes(HeldPaths())) reasons.emplace(index.path, HeldPart{index.path, why, {}});
    static_cast<void>(Hold(std::move(reasons)));
    Settle();
}

} // namespace editor::data
