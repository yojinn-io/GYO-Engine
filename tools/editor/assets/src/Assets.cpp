#include "editor/assets/Assets.hpp"

#include "editor/assets/Soundings.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "asset_builder/CatalogEdits.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <iterator>
#include <set>

namespace editor::assets {
namespace {

namespace Base = GYO::Engine::Base;
namespace Catalogs = GYO::Engine::Asset;
namespace Json = GYO::Engine::Json;
namespace Os = GYO::Engine::OS;

constexpr std::string_view kModelType = "model";
// Kept with the content by the editor, for whoever has no repository: no game reads it.
constexpr std::string_view kEditorsFolder = "_editor/";
constexpr std::string_view kMapSourcesFolder = "maps-src/"; // what maps are baked from
constexpr std::string_view kLicensesFolder = "LICENSES/";

Error Cannot(std::string message, std::string detail) {
    return Error::Make(ErrorCode::CannotPlace, std::move(message), std::move(detail));
}

std::string_view TypeOf(const AssetKind& kind, const bool isPicture) {
    if (isPicture) return GYO::Engine::Image::PngLoader::kTypeName;
    return kind.holds == AssetHolds::Sound ? GYO::Engine::Audio::WavLoader::kTypeName : kModelType;
}

// What an entry of a catalog is to the description; none for one that is of no kind of its.
std::optional<Asset> AssetOf(const Description& description, const Catalogs::CatalogEntry& entry) {
    for (const AssetKind& kind : description.assets) {
        if (entry.type == TypeOf(kind, false)) {
            if (auto owner = OwnerIn(kind.place, entry.path, entry.id.Text())) return Asset{&kind, false, std::move(*owner), entry.id.Text(), entry.path};
        }
        if (kind.pictures && entry.type == TypeOf(kind, true)) {
            if (auto owner = OwnerIn(kind.pictures->path, entry.path)) return Asset{&kind, true, std::move(*owner), entry.id.Text(), entry.path};
        }
    }
    return std::nullopt;
}

void AddUses(const Json::Value& value, const std::string& path, const std::string& member, const std::string_view id, std::vector<Use>& uses) {
    if (const auto text = value.AsString(); text && *text == id) uses.push_back({path, member});
    if (const auto object = value.AsObject()) {
        for (const Json::Member one : *object) AddUses(one.value, path, detail::Join(member, one.key), id, uses);
    }
    if (const auto list = value.AsArray()) {
        std::size_t index = 0;
        for (const Json::Value one : *list) AddUses(one, path, detail::JoinPlace(member, index++), id, uses);
    }
}

Error NoCredit(const std::string_view of) {
    return Cannot("who made it, and for another's its license and where it is from, are to be said", std::string(of));
}

bool HasError(const Incoming& incoming) {
    return std::ranges::any_of(incoming.checked.problems, [](const Problem& one) { return one.severity == Severity::Error; });
}

Problem OfFile(std::string path, Phrase message, const Severity severity = Severity::Error, std::string detail = {}) {
    return {.severity = severity, .path = std::move(path), .message = std::move(message), .detail = std::move(detail)};
}

std::string FileNameOf(const std::string_view path) {
    return std::string(path.substr(path.find_last_of("/\\") + 1)); // npos + 1 is 0
}

std::string SizeOf(const PictureFacts& facts) {
    return std::to_string(facts.width) + " × " + std::to_string(facts.height);
}

} // namespace

std::vector<SavePlan::Write> InOrder(const std::vector<SavePlan::Write>& files, const std::vector<SavePlan::Write>& registrations) {
    std::vector<SavePlan::Write> writes;
    std::ranges::copy_if(files, std::back_inserter(writes), [](const SavePlan::Write& one) { return one.text.has_value(); });
    writes.insert(writes.end(), registrations.begin(), registrations.end());
    std::ranges::copy_if(files, std::back_inserter(writes), [](const SavePlan::Write& one) { return !one.text; });
    return writes;
}

Result<Assets> Assets::Open(std::shared_ptr<const Project> project, Workspace workspace) {
    Assets assets(std::move(project), std::move(workspace));
    if (auto read = assets.ReadAgain(); !read) return Base::Err(std::move(read).error());
    return assets;
}

Result<void> Assets::Follow(std::shared_ptr<const Project> project) {
    std::swap(project_, project);
    auto read = ReadAgain();
    if (!read) std::swap(project_, project);
    return read;
}

Result<void> Assets::ReadAgain() {
    auto content = Catalogs::ReadContent(project_->content);
    if (!content) return Base::Err(Error::Make(ErrorCode::ReadFailed, "the catalogs cannot be read", Base::Describe(content.error())));
    const auto text = ReadTextIfPresent(project_->PathOf(std::string(kCreditsPath)));
    if (!text) return Base::Err(text.error());
    auto credits = ParseCredits(text->value_or(std::string()));
    if (!credits) return Base::Err(std::move(credits).error());
    content_ = std::move(*content);
    credits_ = std::move(*credits);
    all_.clear();
    for (const Catalogs::Catalog& catalog : content_.catalogs) {
        for (const Catalogs::CatalogEntry& entry : catalog.assets) {
            if (auto asset = AssetOf(project_->description, entry)) all_.push_back(std::move(*asset));
        }
    }
    return {};
}

Result<Asset> Assets::Find(const std::string_view id) const {
    const auto found = std::ranges::find(all_, id, &Asset::id);
    if (found == all_.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "no such asset", std::string(id)));
    return *found;
}

std::optional<Credit> Assets::CreditOf(const std::string_view id) const {
    const auto found = credits_.find(id);
    return found == credits_.end() ? std::nullopt : std::optional(found->second);
}

std::vector<Use> Assets::UsesOf(const std::string_view id, const std::span<const Candidate> open) const {
    std::vector<Use> uses;
    const auto look = [&](const std::string& path, const std::string_view text) {
        if (text.find(id) == std::string_view::npos) return;
        if (const auto document = Json::Parse(text)) {
            AddUses(document->Root(), path, {}, id, uses);
        } else {
            uses.push_back({path, {}});
        }
    };
    for (const Catalogs::Catalog& catalog : content_.catalogs) {
        for (const Catalogs::CatalogEntry& entry : catalog.assets) {
            if (Catalogs::PathExtension(entry.path) != "json") continue;
            if (const auto text = ReadText(project_->PathOf(entry.path))) look(entry.path, *text);
        }
    }
    for (const std::string& path : workspace_.AllOf(KeptKind::Draft)) {
        const auto draft = workspace_.Read(KeptKind::Draft, path);
        if (draft && *draft) {
            look(path, (*draft)->text);
        } else if (const auto text = ReadText(workspace_.PathOf(KeptKind::Draft, path))) {
            look(path, *text);
        }
    }
    for (const Candidate& one : open) look(one.path, one.text);
    // A place in the file, in its draft and in what is open is one.
    std::vector<Use> once;
    for (Use& use : uses) {
        if (std::ranges::find(once, use) == once.end()) once.push_back(std::move(use));
    }
    return once;
}

Result<std::vector<Asset>> Assets::SameAs(const Asset& asset) const {
    const auto bytes = FileAt(asset.path);
    if (!bytes) return Base::Err(bytes.error());
    std::vector<Asset> same;
    if (!*bytes) return same;
    for (const Asset& one : all_) {
        if (one.id == asset.id || TypeOf(*one.kind, one.isPicture) != TypeOf(*asset.kind, asset.isPicture)) continue;
        const auto status = Os::Files::Stat(project_->PathOf(one.path));
        if (!status || status->sizeBytes != (*bytes)->size()) continue;
        if (const auto others = BytesOf(one); others && *others == **bytes) same.push_back(one);
    }
    return same;
}

Problems Assets::Check() const {
    Problems problems;
    std::set<std::string, std::less<>> registered;
    for (const Catalogs::Catalog& catalog : content_.catalogs) {
        for (const Catalogs::CatalogEntry& entry : catalog.assets) registered.insert(entry.path);
    }
    for (const Asset& asset : all_) {
        const auto isThere = Os::Files::Exists(project_->PathOf(asset.path));
        if (isThere && !*isThere) problems.push_back(OfFile(asset.path, {"asset.no_file", {{"id", asset.id}}}));
    }
    for (const std::string& path : FilesUnder(project_->content)) {
        if (FileNameOf(path).starts_with('.') || registered.contains(path)) continue;
        if (project_->description.IsAssetFile(path)) problems.push_back(OfFile(path, {"asset.not_registered", {}}));
    }
    return problems;
}

Problems Assets::CheckSoundings(const std::vector<Candidate>& candidates) const {
    Problems problems;
    std::set<std::string> checked;
    for (const Asset& asset : all_) {
        const auto files = SoundingOf(*project_, asset);
        if (files && checked.insert(files->from).second) std::ranges::move(CheckSounding(*project_, content_, *files, candidates, lengths_), std::back_inserter(problems));
    }
    return problems;
}

Problems Assets::CheckAll(const std::string& base) const {
    Problems problems = Check();
    const auto isAsBefore = [&](const std::string& path) {
        if (base.empty()) return false;
        const auto now = ReadText(project_->PathOf(path), kMostSourceBytes);
        const auto before = ReadText(base + "/" + path, kMostSourceBytes);
        return now && before && *now == *before;
    };
    std::ranges::move(CheckSoundings({}), std::back_inserter(problems));
    std::erase_if(problems, [&](const Problem& one) { return isAsBefore(one.path); });
    // What no kind is about, as a file of a model that no game reads: it can have more in it than anybody looks at.
    std::set<std::string, std::less<>> known{std::string(Catalogs::kContentManifestName)};
    for (const Problem& one : problems) known.insert(one.path);
    known.insert(content_.manifest.catalogs.begin(), content_.manifest.catalogs.end());
    for (const Catalogs::Catalog& catalog : content_.catalogs) {
        for (const Catalogs::CatalogEntry& entry : catalog.assets) known.insert(entry.path);
    }
    for (const std::string& path : FilesUnder(project_->content)) {
        const bool isOther = path.starts_with(kEditorsFolder) || path.starts_with(kMapSourcesFolder) || path.starts_with(kLicensesFolder) || FileNameOf(path).starts_with('.');
        if (!isOther && !known.contains(path) && !isAsBefore(path)) problems.push_back(OfFile(path, {"asset.not_registered", {}}, Severity::Warning));
    }
    for (const Asset& asset : all_) {
        const auto status = Os::Files::Stat(project_->PathOf(asset.path));
        if (!status || status->kind != Os::Files::FileKind::Regular || isAsBefore(asset.path)) continue; // that it is not there has been said
        const std::size_t most = MostBytesOf(asset.kind->holds, asset.isPicture);
        const Problems size = CheckSize(status->sizeBytes, most);
        for (Problem one : size) {
            one.path = asset.path;
            problems.push_back(std::move(one));
        }
        if (!credits_.contains(asset.id)) problems.push_back(OfFile(asset.path, {"asset.no_credit", {}}, Severity::Warning));
        const auto bytes = status->sizeBytes > most || (!asset.isPicture && asset.kind->holds != AssetHolds::Sound) ? std::nullopt : std::optional(BytesOf(asset));
        if (!bytes || !*bytes) continue;
        const Checked checked = asset.isPicture ? CheckPicture(**bytes) : CheckSound(**bytes, FileNameOf(asset.path));
        for (Problem one : checked.problems) {
            if (!size.empty() && std::get<Phrase>(one.message).word == std::get<Phrase>(size.front().message).word) continue;
            one.path = asset.path;
            problems.push_back(std::move(one));
        }
        if (HasErrorIn(checked.problems, {}) || checked.bytes == **bytes) continue;
        if (asset.isPicture || checked.sound->isRead) {
            problems.push_back(OfFile(asset.path, {"asset.has_extras", {}}, Severity::Warning));
        } else {
            problems.push_back(OfFile(asset.path, {"asset.not_as_played", {}}));
        }
    }
    return problems;
}

Problems Assets::PlaceProblems(const Incoming& incoming) const {
    const auto taken = [&] { return Problems{OfFile(incoming.path, {"asset.name_taken", {{"name", FileNameOf(incoming.path)}}})}; };
    if (!Catalogs::IsValidAssetId(incoming.id)) return {OfFile(incoming.path, {"asset.id_too_long", {}})};
    for (const Catalogs::Catalog& catalog : content_.catalogs) {
        for (const Catalogs::CatalogEntry& entry : catalog.assets) {
            if (entry.id.Text() == incoming.id || LowerCase(entry.path) == LowerCase(incoming.path)) return taken();
        }
    }
    // One that is not registered: the same is only to be registered, as after an import that did not get to its end.
    const std::string folder = incoming.path.substr(0, incoming.path.find_last_of('/') + 1);
    for (const std::string& name : FilesUnder(project_->PathOf(folder.substr(0, folder.size() - (folder.empty() ? 0 : 1))))) {
        if (LowerCase(folder + name) != LowerCase(incoming.path)) continue;
        const auto there = FileAt(folder + name);
        if (folder + name != incoming.path || !there || *there != incoming.checked.bytes) return taken();
    }
    return {};
}

Result<Incoming> Assets::LookAt(const std::string_view kind, const std::string& file, std::optional<std::string> name) const {
    const auto found = std::ranges::find(project_->description.assets, kind, &AssetKind::name);
    if (found == project_->description.assets.end() || !found->canAdd || found->holds != AssetHolds::Sound) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "no kind of assets new ones are brought in of", std::string(kind)));
    }
    const auto bytes = ReadText(file, kMostSourceBytes);
    if (!bytes) return Base::Err(bytes.error());
    Incoming incoming{{}, {}, CheckSound(*bytes, FileNameOf(file))};
    Problems& problems = incoming.checked.problems;
    const std::string source = FileNameOf(file);
    const auto called = AssetName(name ? *name : source.substr(0, source.find_last_of('.')));
    if (!called) {
        problems.push_back(OfFile({}, {"asset.needs_name", {{"file", name.value_or(source)}}}));
    } else {
        AssetPlace place = PlaceOf(found->place, {}, *called + "." + std::string(GYO::Engine::Audio::WavLoader::kFormats.front()), LowerCase(*called));
        incoming.id = std::move(place.id);
        incoming.path = std::move(place.path);
        const Problems wrong = PlaceProblems(incoming);
        problems.insert(problems.end(), wrong.begin(), wrong.end());
    }
    return incoming;
}

Result<Incoming> Assets::LookAt(const Asset& instead, const std::string& file) const {
    if (!instead.isPicture && instead.kind->holds != AssetHolds::Sound) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "not of a kind that is exchanged", instead.id));
    }
    const auto bytes = ReadText(file, kMostSourceBytes);
    if (!bytes) return Base::Err(bytes.error());
    Incoming incoming{instead.id, instead.path, instead.isPicture ? CheckPicture(*bytes) : CheckSound(*bytes, FileNameOf(file))};
    const auto now = incoming.checked.picture ? BytesOf(instead) : Result<std::string>(std::string());
    if (const auto before = now && instead.isPicture ? CheckPicture(*now).picture : std::nullopt; before && incoming.checked.picture) {
        const std::string sizes[] = {SizeOf(*before), SizeOf(*incoming.checked.picture)};
        if (sizes[0] != sizes[1]) {
            incoming.checked.problems.push_back(OfFile(instead.path, {"asset.new_size", {{"before", sizes[0]}, {"after", sizes[1]}}}, Severity::Warning));
        }
    }
    return incoming;
}

Result<void> Assets::Import(const std::string_view kind, std::vector<Incoming> incoming, const Credit& credit) {
    const auto found = std::ranges::find(project_->description.assets, kind, &AssetKind::name);
    if (found == project_->description.assets.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "no such kind of assets", std::string(kind)));
    if (!credit.IsWhole()) return Base::Err(NoCredit(kind));
    Step step;
    std::set<std::string> places;
    for (Incoming& one : incoming) {
        // Its place may have been taken since it was looked at.
        if (HasError(one) || !PlaceProblems(one).empty()) return Base::Err(Cannot("there is something wrong with it", one.path));
        if (!places.insert(LowerCase(one.path)).second) return Base::Err(Cannot("two would have the same name", one.path));
        // One that was there, and only not registered, is there after going back too.
        auto there = FileAt(one.path);
        if (!there) return Base::Err(std::move(there).error());
        step.files[one.path] = {std::move(*there), std::move(one.checked.bytes)};
        step.registrations[one.id].after = Registration{{}, std::string(TypeOf(*found, false)), one.path, {}};
        step.credits[one.id] = {CreditOf(one.id), credit};
    }
    return Do(std::move(step), {});
}

Result<void> Assets::Replace(const Asset& asset, const Incoming& incoming, const std::vector<Asset>& also, const std::optional<Credit>& credit) {
    if (incoming.id != asset.id || HasError(incoming)) return Base::Err(Cannot("there is something wrong with it", asset.path));
    if (credit && !credit->IsWhole()) return Base::Err(NoCredit(asset.id));
    const auto same = SameAs(asset);
    if (!same) return Base::Err(same.error());
    std::vector<Asset> all{asset};
    for (const Asset& one : also) {
        if (std::ranges::find(*same, one.id, &Asset::id) == same->end()) return Base::Err(Cannot("it is not the same as the one that is replaced", one.id));
        all.push_back(one);
    }
    Step step;
    for (const Asset& one : all) {
        auto bytes = FileAt(one.path); // one that is gone is replaced as well
        if (!bytes) return Base::Err(std::move(bytes).error());
        if (*bytes != incoming.checked.bytes) step.files[one.path] = {std::move(*bytes), incoming.checked.bytes};
        if (credit && CreditOf(one.id) != credit) step.credits[one.id] = {CreditOf(one.id), credit};
    }
    if (step.files.empty() && step.credits.empty()) return {}; // it is that one already
    return Do(std::move(step), {});
}

Result<void> Assets::Export(const Asset& asset, const std::string& file, const bool isOver) const {
    const auto bytes = BytesOf(asset);
    if (!bytes) return Base::Err(bytes.error());
    const auto absolute = Os::Files::MakeAbsolute(file);
    if (!absolute) return Base::Err(Error::Make(ErrorCode::WriteFailed, "cannot write", Base::CauseDetail(absolute.error(), file)));
    const std::string folder = OneSpelling(absolute->substr(0, absolute->find_last_of("/\\"))) + "/";
    for (const std::string& own : {project_->content, project_->folder}) {
        if (folder.starts_with(OneSpelling(own) + "/")) return Base::Err(Cannot("a copy does not go into the game's own folders", file));
    }
    if (const auto isThere = Os::Files::Exists(file); !isThere || (*isThere && !isOver)) return Base::Err(Cannot("there is a file already", file));
    return WriteTextReplacing(file, *bytes);
}

Result<void> Assets::Remove(const Asset& asset, const std::span<const Candidate> open) {
    if (asset.isPicture || !asset.kind->canAdd || asset.kind->holds != AssetHolds::Sound) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "not of a kind that is taken out", asset.id));
    }
    for (std::size_t index = 0; index < content_.catalogs.size(); ++index) {
        for (const Catalogs::CatalogEntry& entry : content_.catalogs[index].assets) {
            if (entry.id.Text() != asset.id) continue;
            // Going back could not register it as it was.
            if (entry.format || !entry.extra.empty()) return Base::Err(Cannot("its registration says more than the editor writes", asset.id));
            auto bytes = FileAt(asset.path); // one that is gone is taken out of the catalog
            if (!bytes) return Base::Err(std::move(bytes).error());
            Step step;
            step.files[asset.path].before = std::move(*bytes);
            step.registrations[asset.id].before = Registration{content_.manifest.catalogs[index], entry.type, entry.path, entry.settings};
            if (const auto credit = CreditOf(asset.id)) step.credits[asset.id].before = credit;
            return Do(std::move(step), open);
        }
    }
    return Base::Err(Error::Make(ErrorCode::Unknown, "no such asset", asset.id));
}

Result<void> Assets::Do(Step step, const std::span<const Candidate> open) {
    if (auto written = Write(step, false, open); !written) return written;
    steps_.resize(done_);
    steps_.push_back(std::move(step));
    ++done_;
    return {};
}

Result<void> Assets::Undo(const std::span<const Candidate> open) {
    if (!CanUndo()) return {};
    if (auto written = Write(steps_[done_ - 1], true, open); !written) return written;
    --done_;
    return {};
}

Result<void> Assets::Redo(const std::span<const Candidate> open) {
    if (!CanRedo()) return {};
    if (auto written = Write(steps_[done_], false, open); !written) return written;
    ++done_;
    return {};
}

Result<void> Assets::Write(const Step& step, const bool back, const std::span<const Candidate> open) {
    // The game's data may have been saved since, with something new that uses one.
    if (auto read = ReadAgain(); !read) return read;
    const auto to = [&](const auto& turn) -> const auto& { return back ? turn.before : turn.after; };
    const auto from = [&](const auto& turn) -> const auto& { return back ? turn.after : turn.before; };
    std::vector<asset_builder::RegistrationRequest> requests;
    std::vector<std::string> removals;
    for (const auto& [id, turn] : step.registrations) {
        if (const auto& entry = to(turn)) {
            requests.push_back({id, entry->type, entry->path, entry->catalog.empty() ? std::nullopt : std::optional(entry->catalog), entry->settings});
            continue;
        }
        if (const auto uses = UsesOf(id, open); !uses.empty()) return Base::Err(Cannot("something uses it", id + ": " + uses.front().path));
        removals.push_back(id);
    }
    for (const auto& [path, turn] : step.files) {
        const auto there = FileAt(path);
        if (!there) return Base::Err(there.error());
        // One that is as it is to be already was written by a step that did not get to its end.
        if (*there != from(turn) && *there != to(turn)) return Base::Err(Error::Make(ErrorCode::ChangedOutside, "the file is another one by now", path));
    }
    const auto plan = asset_builder::PlanCatalogEdits(content_, requests, removals);
    if (!plan) return Base::Err(Cannot("it cannot be registered", Base::Describe(plan.error())));
    Credits credits = credits_;
    for (const auto& [id, turn] : step.credits) {
        credits.erase(id);
        if (const auto& credit = to(turn)) credits.emplace(id, *credit);
    }
    const auto text = WriteCredits(credits);
    if (!text) return Base::Err(text.error());

    std::vector<SavePlan::Write> files;
    for (const auto& [path, turn] : step.files) files.push_back({path, to(turn)});
    std::vector<SavePlan::Write> registrations;
    if (credits != credits_) registrations.push_back({std::string(kCreditsPath), *text});
    for (const asset_builder::CatalogEdit& edit : plan->edits) registrations.push_back({edit.contentPath, edit.text});
    for (const SavePlan::Write& write : InOrder(files, registrations)) {
        const std::string path = project_->PathOf(write.path);
        if (auto written = write.text ? WriteTextReplacing(path, *write.text) : RemoveIfPresent(path); !written) return written;
    }
    return ReadAgain();
}

} // namespace editor::assets
