#include "editor/data/Batch.hpp"

#include "editor/data/DataFile.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <iterator>

namespace editor::data {
namespace {

namespace Asset = GYO::Engine::Asset;

bool Has(const std::vector<std::string>& all, const std::string& one) { return std::ranges::find(all, one) != all.end(); }

// The group or the row a member is in: "pools[0].entries[2]" of "pools[0].entries[2].rounds"; empty at the top.
std::string Around(const std::string& member) {
    const std::size_t dot = member.rfind('.');
    return dot == std::string::npos ? std::string() : member.substr(0, dot);
}

// theirs with what mine took out of base gone and what it put in there, each after the one it follows in mine.
template <class Goes>
std::vector<std::string> Merged(const std::vector<std::string>& theirs, const IndexEdit& edit, const bool onlyAdds, const Goes& goes) {
    std::vector<std::string> merged = theirs;
    std::erase_if(merged, [&](const std::string& name) { return !onlyAdds && Has(edit.base, name) && !Has(edit.mine, name) && goes(name); });
    auto after = merged.begin();
    for (const std::string& name : edit.mine) {
        if (const auto there = std::ranges::find(merged, name); there != merged.end()) after = std::next(there);
        else if (!Has(edit.base, name) && goes(name)) after = std::next(merged.insert(after, name));
    }
    return merged;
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

Batch::Batch(Records now, Asset::Content catalogs, std::vector<Part> parts, std::vector<IndexEdit> indexes)
    : now_(std::move(now)), with_(now_), whole_(now_), catalogs_(std::move(catalogs)), indexes_(std::move(indexes)) {
    Reasons reasons;
    for (Part& part : parts) {
        std::shared_ptr<const FileContent> content;
        if (part.text) {
            auto read = FileContent::Read(*part.text, part.path);
            if (read) content = std::move(*read);
            else reasons[part.path] = {part.path, {"save.draft_errors", {}},
                                       {{.path = part.path, .message = Phrase{"records.unread", {{"file", part.path}}},
                                         .detail = GYO::Engine::Base::Describe(read.error())}}};
        }
        if (!part.held.word.empty()) reasons[part.path] = {part.path, part.held, {}};
        moving_.push_back({std::move(part), std::move(content)});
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
        auto file = DataFile::Read(edit.text, kind == nullptr ? edit.kind : kind->index);
        if (kind == nullptr || entries == nullptr || !file) continue; // what needs it is found wrong without it
        std::vector<std::string> theirs;
        for (const Entry& entry : *entries) theirs.push_back(entry.name);
        const auto merged = Merged(theirs, edit, onlyAdds, [&](const std::string& name) {
            const auto path = Asset::ResolveReferencePath(kind->index, name);
            return path && !without.contains(*path);
        });
        if (merged == theirs || !file->Set({kind->member, ListText(merged)})) continue;
        changed.push_back({kind->index, file->Write()});
    }
    return changed;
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
        const Entry* const entry = one.part.text ? ListedIn(with_, one.part.path) : nullptr;
        if (entry == nullptr || entry->kind->registerId.empty() || IsRegistered(catalogs_, entry->path)) continue;
        requests.push_back({.id = WithId(entry->kind->registerId, entry->id), .type = entry->kind->registerType, .path = entry->path});
    }
    return requests;
}

void Batch::CheckRegistrations(Reasons& reasons) const {
    Asset::Content planned = catalogs_;
    for (const asset_builder::RegistrationRequest& request : Requests()) {
        auto plan = asset_builder::PlanCatalogEdits(planned, std::span(&request, 1));
        // An id that is there already is another file's.
        if (plan && !plan->registrations.front().previousPath) {
            planned = std::move(plan->planned);
            continue;
        }
        Problem problem{.path = request.path, .message = Phrase{"batch.cannot_register", {{"id", request.id}}}};
        if (!plan) problem.detail = GYO::Engine::Base::Describe(plan.error());
        reasons.try_emplace(request.path, HeldPart{request.path, {"save.draft_errors", {}}, {std::move(problem)}});
    }
}

std::vector<Part> Batch::Writes() const {
    std::vector<Part> writes;
    const auto write = [&](const std::string& path, const std::string& text) { writes.push_back({path, text}); };
    const auto catalogs = [&](const Asset::Content& from, const std::vector<asset_builder::RegistrationRequest>& requests,
                              const std::vector<std::string>& removals) {
        auto plan = asset_builder::PlanCatalogEdits(from, requests, removals);
        if (!plan) return from; // each was planned before it was let through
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
        if (!one.part.text || ListedIn(now_, one.part.path) != nullptr || ListedIn(with_, one.part.path) == nullptr) continue;
        write(one.part.path, *one.part.text);
        written.insert(one.part.path);
    }
    const Asset::Content registered = catalogs(catalogs_, Requests(), {});
    for (const RecordKind* const kind : kinds) {
        if (const Candidate* const index = indexOf(grown, *kind)) write(index->path, index->text);
        for (const Moving& one : moving_) {
            const Entry* const entry = one.part.text && !written.contains(one.part.path) ? ListedIn(now_, one.part.path) : nullptr;
            if (entry == nullptr || entry->kind->name != kind->name) continue;
            write(one.part.path, *one.part.text);
            written.insert(one.part.path);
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
    for (const Moving& one : moving_) {
        const Entry* const entry = one.part.text ? nullptr : ListedIn(now_, one.part.path);
        if (entry == nullptr || entry->kind->registerId.empty()) continue;
        const std::string id = WithId(entry->kind->registerId, entry->id);
        // Only what a new one would have been given: another id is somebody's own.
        for (const Asset::Catalog& catalog : registered.catalogs) {
            for (const Asset::CatalogEntry& asset : catalog.assets) {
                if (asset.id.Text() == id && asset.path == entry->path && asset.type == entry->kind->registerType) removals.push_back(id);
            }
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
    const auto moves = [&](const std::string& path) {
        return std::ranges::any_of(moving_, [&](const Moving& one) { return one.part.path == path; });
    };
    const auto goes = [&](const std::string& path) {
        return std::ranges::any_of(moving_, [&](const Moving& one) { return !one.part.text && one.part.path == path; });
    };
    // Two files that do not go together say which the other is.
    if (const auto* phrase = std::get_if<Phrase>(&problem.message)) {
        for (const auto& [name, value] : phrase->values) {
            if (name == "file" && moves(value)) return {value};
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
            if (moves(path)) blamed.insert(path);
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
    for (const Problem& problem : problems) {
        const bool isPart = std::ranges::any_of(moving_, [&](const Moving& one) { return one.part.text && one.part.path == problem.path; });
        if (problem.severity != Severity::Error || problem.path.empty() || isPart || before.contains({problem.path, problem.object})) continue;
        for (const std::string& path : Blamed(problem)) {
            HeldPart& held = reasons.try_emplace(path, HeldPart{path, {"save.draft_breaks", {{"path", problem.path}}}, {}}).first->second;
            if (held.why.word == "save.draft_breaks") held.problems.push_back(problem);
        }
    }
}

bool Batch::Hold(Reasons reasons) {
    std::erase_if(moving_, [&](const Moving& one) { return reasons.contains(one.part.path); });
    const bool any = !reasons.empty();
    for (auto& [path, held] : reasons) held_.push_back(std::move(held));
    return any;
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
        for (const Moving& one : moving_) {
            Problems errors = ErrorsIn(with_, one);
            if (errors.empty() && one.part.text && ListedIn(with_, one.part.path) == nullptr && !with_.IsScene(one.part.path)) {
                // Its index cannot be read, or has not got it any more.
                reasons.emplace(one.part.path, HeldPart{one.part.path, {"save.draft_not_reached_unknown", {}}, {}});
            }
            if (errors.empty()) continue;
            const auto waited = WaitsFor(errors);
            Phrase why = waited ? Phrase{"save.draft_waits", {{"file", *waited}}} : Phrase{"save.draft_errors", {}};
            reasons.emplace(one.part.path, HeldPart{one.part.path, std::move(why), std::move(errors)});
        }
        CheckRegistrations(reasons);
        Outside(with_.Wrong(), before, reasons);
    } while (Hold(std::move(reasons)));
}

bool Batch::Judge(const CheckAnswer& disk, const CheckAnswer& going) {
    std::set<Place> before;
    for (const Problem& problem : disk.problems) before.insert({problem.path, problem.object});
    for (const CheckAnswer::Unread& unread : disk.unread) before.insert({unread.path, unread.object});
    Reasons reasons;
    for (const Moving& one : moving_) {
        const std::string& path = one.part.path;
        if (!one.part.text) continue;
        Problems errors = going.problems;
        std::erase_if(errors, [&](const Problem& problem) { return problem.path != path; });
        const auto unread = std::ranges::find(going.unread, path, &CheckAnswer::Unread::path);
        if (HasErrorIn(errors, path)) {
            reasons.emplace(path, HeldPart{path, {"save.draft_errors", {}}, std::move(errors)});
        } else if (unread != going.unread.end()) {
            reasons.emplace(path, HeldPart{path, {"save.draft_not_reached", {{"path", unread->because}}}, {}});
        } else if (!going.Checked(path)) {
            reasons.emplace(path, HeldPart{path, {"save.draft_not_reached_unknown", {}}, {}});
        }
    }
    Outside(going.problems, before, reasons);
    if (!Hold(std::move(reasons))) return false;
    Settle();
    return true;
}

void Batch::HoldAll(const Phrase& why) {
    Reasons reasons;
    for (const Moving& one : moving_) reasons.emplace(one.part.path, HeldPart{one.part.path, why, {}});
    static_cast<void>(Hold(std::move(reasons)));
}

} // namespace editor::data
