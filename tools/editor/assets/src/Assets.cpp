#include "editor/assets/Assets.hpp"

#include "editor/assets/Shown.hpp"
#include "editor/assets/Soundings.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "asset_builder/CatalogEdits.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/json/Writer.hpp"
#include "engine/model/FbxLoader.hpp"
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

// Kept with the content by the editor, for whoever has no repository: no game reads it.
constexpr std::string_view kEditorsFolder = "_editor/";
constexpr std::string_view kMapSourcesFolder = "maps-src/"; // what maps are baked from
constexpr std::string_view kLicensesFolder = "LICENSES/";
constexpr std::string_view kSourcesSchema = "gyo.editor_sources"; // on this computer alone

Error Cannot(std::string message, std::string detail) {
    return Error::Make(ErrorCode::CannotPlace, std::move(message), std::move(detail));
}

std::string_view TypeOf(const AssetKind& kind, const bool isPicture) {
    if (isPicture) return GYO::Engine::Image::PngLoader::kTypeName;
    return CatalogTypeOf(kind.holds);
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

std::string StemOf(const std::string_view path) {
    const std::string file = FileNameOf(path);
    return file.substr(0, file.find_last_of('.'));
}

std::string SourcesPath(const Workspace& workspace) { return workspace.Folder() + "/sources.json"; }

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
    // One that cannot be read is as none: a file has to be chosen once more.
    const auto text = ReadTextIfPresent(SourcesPath(assets.workspace_));
    const auto document = detail::ReadFormat(text && *text ? std::string_view(**text) : std::string_view(), kSourcesSchema, "sources.json");
    if (const auto files = document ? document->Root().AsObject()->Find("files") : std::nullopt; files && files->AsObject()) {
        for (const Json::Member one : *files->AsObject()) {
            if (const auto file = one.value.AsString()) assets.sources_.emplace(one.key, *file);
        }
    }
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

std::optional<std::string> Assets::SourceOf(const std::string_view id) const {
    const auto found = sources_.find(id);
    if (found == sources_.end()) return std::nullopt;
    const auto isThere = Os::Files::Exists(found->second);
    return isThere && *isThere ? std::optional(found->second) : std::nullopt;
}

void Assets::Remember(const Incoming& incoming) {
    if (incoming.source.empty() || OneSpelling(incoming.source) == OneSpelling(project_->PathOf(incoming.path))) return; // that is the asset
    sources_.insert_or_assign(incoming.id, incoming.source);
    std::string text;
    Json::Writer writer(text, {.indent = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kSourcesSchema);
    writer.Key("version");
    writer.Int(1);
    writer.Key("files");
    writer.BeginObject();
    for (const auto& [id, file] : sources_) {
        writer.Key(id);
        writer.String(file);
    }
    writer.EndObject();
    writer.EndObject();
    // Without it only this has to be chosen again the next time.
    if (writer.Finish()) static_cast<void>(WriteTextReplacing(SourcesPath(workspace_), text));
}

const std::optional<std::vector<std::string>>& Assets::PicturesOf(const Asset& model) const {
    const std::string file = project_->PathOf(model.path);
    return pictures_.Of(file, [&]() -> std::optional<std::vector<std::string>> {
        const auto bytes = ReadTextIfPresent(file, kMostSourceBytes);
        auto shown = bytes && *bytes ? std::optional(ReadModel(**bytes, model.path)) : std::nullopt;
        if (!shown || !*shown) return std::nullopt;
        std::vector<std::string> pictures = std::move((*shown)->pictures);
        std::ranges::sort(pictures);
        pictures.erase(std::ranges::unique(pictures).begin(), pictures.end());
        std::erase(pictures, std::string());
        return pictures;
    });
}

std::vector<Asset> Assets::ModelsWith(const std::string_view picture) const {
    std::vector<Asset> models;
    for (const Asset& one : all_) {
        if (one.isPicture || one.kind->holds != AssetHolds::Model) continue;
        if (const auto& its = PicturesOf(one); its && std::ranges::find(*its, picture) != its->end()) models.push_back(one);
    }
    return models;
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
    for (const Asset& asset : all_) {
        if (asset.isPicture || asset.kind->holds != AssetHolds::Model) continue;
        for (const std::string& path : PicturesOf(asset).value_or(std::vector<std::string>())) {
            // One that is there and not registered is said below, one that is registered and not there above.
            if (registered.contains(path)) continue;
            const auto isThere = Os::Files::Exists(project_->PathOf(path));
            if (isThere && !*isThere) problems.push_back(OfFile(asset.path, {"asset.no_picture", {{"file", FileNameOf(path)}, {"at", path}}}));
        }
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
        const auto bytes = status->sizeBytes > most || (!asset.isPicture && asset.kind->holds == AssetHolds::Clips) ? std::nullopt : std::optional(BytesOf(asset));
        if (!bytes || !*bytes) continue;
        const bool isModel = !asset.isPicture && asset.kind->holds == AssetHolds::Model;
        const Checked checked = asset.isPicture ? CheckPicture(**bytes) : isModel ? CheckModel(**bytes, *asset.kind, asset.owner, asset.path) : CheckSound(**bytes, FileNameOf(asset.path));
        for (Problem one : checked.problems) {
            if (!size.empty() && one.message == size.front().message) continue;
            one.path = asset.path;
            problems.push_back(std::move(one));
        }
        if (HasErrorIn(checked.problems, {}) || checked.bytes == **bytes) continue;
        if (isModel) {
            problems.push_back(OfFile(asset.path, {"asset.has_paths", {{"count", std::to_string(checked.model->paths)}}}, Severity::Warning));
        } else if (asset.isPicture || checked.sound->isRead) {
            problems.push_back(OfFile(asset.path, {"asset.has_extras", {}}, Severity::Warning));
        } else {
            problems.push_back(OfFile(asset.path, {"asset.not_as_played", {}}));
        }
    }
    return problems;
}

Problems Assets::PlaceProblems(const Incoming& incoming) const {
    const auto taken = [&] { return Problems{OfFile(incoming.path, {incoming.checked.picture ? "asset.picture_taken" : "asset.name_taken", {{"name", FileNameOf(incoming.path)}}})}; };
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
        const bool isItself = OneSpelling(incoming.source) == OneSpelling(project_->PathOf(incoming.path));
        if (folder + name != incoming.path || !there || (*there != incoming.checked.bytes && !isItself)) return taken();
    }
    return {};
}

Result<Incoming> Assets::LookAt(const std::string_view kind, const std::string& file, std::optional<std::string> name) const {
    const auto found = std::ranges::find(project_->description.assets, kind, &AssetKind::name);
    if (found == project_->description.assets.end() || !found->canAdd || found->holds == AssetHolds::Clips) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "no kind of assets new ones are brought in of", std::string(kind)));
    }
    const bool isModel = found->holds == AssetHolds::Model;
    const bool isInSets = !found->owner.Empty();
    const std::string source = FileNameOf(file);
    const auto called = AssetName(name && !isInSets ? *name : StemOf(file));
    const auto owner = isInSets ? SetName(name ? *name : StemOf(file)) : std::optional(std::string());
    const bool isNamed = owner && (called || isInSets);
    // With no name yet it is looked at as if it had one: what is wrong with it is to be said all the same.
    const std::string set = owner.value_or("_");
    const std::string stem = called.value_or(isInSets ? set : "_");
    AssetPlace place = PlaceOf(found->place, set, stem + "." + std::string(isModel ? GYO::Engine::Model::FbxLoader::kFormats.front() : GYO::Engine::Audio::WavLoader::kFormats.front()), LowerCase(stem));
    Incoming incoming{.id = std::move(place.id), .path = std::move(place.path), .checked = {}, .source = file, .owner = set};
    if (isModel) {
        auto looked = LookAtModel(*found, std::move(incoming), true);
        if (!looked) return looked;
        incoming = std::move(*looked);
    } else {
        const auto bytes = ReadText(file, kMostSourceBytes);
        if (!bytes) return Base::Err(bytes.error());
        incoming.checked = CheckSound(*bytes, source);
    }
    Problems& problems = incoming.checked.problems;
    if (!isNamed) {
        problems.push_back(OfFile({}, {"asset.needs_name", {{"file", name.value_or(source)}}}));
        incoming.id.clear();
        incoming.path.clear();
        return incoming;
    }
    const bool isOthers = std::ranges::any_of(project_->description.assets, [&](const AssetKind& one) { return &one != &*found && OwnerIn(one.place.path, incoming.path); });
    const Problems wrong = isOthers ? Problems{OfFile(incoming.path, {"asset.set_taken", {{"name", set}}})} : PlaceProblems(incoming);
    problems.insert(problems.end(), wrong.begin(), wrong.end());
    return incoming;
}

Result<Incoming> Assets::LookAtModel(const AssetKind& kind, Incoming at, const bool isNew) const {
    const auto bytes = ReadText(at.source, kMostSourceBytes);
    if (!bytes) return Base::Err(bytes.error());
    at.checked = CheckModel(*bytes, kind, at.owner, at.path);
    Problems& problems = at.checked.problems;
    if (at.checked.model && at.checked.model->paths > 0) problems.push_back(OfFile({}, {"asset.paths_gone", {{"count", std::to_string(at.checked.model->paths)}}}, Severity::Warning));
    for (const NamedPicture& picture : at.checked.pictures) {
        Incoming one = LookAtPicture(kind, at, picture, isNew);
        std::ranges::copy(one.checked.problems, std::back_inserter(problems));
        at.pictures.push_back(std::move(one));
    }
    return at;
}

Incoming Assets::LookAtPicture(const AssetKind& kind, const Incoming& model, const NamedPicture& picture, const bool isNew) const {
    const std::string name = FileNameOf(picture.written);
    // An exporter that is not told otherwise writes the whole place on the computer.
    const bool isWhole = picture.written.starts_with('/') || picture.written.starts_with('\\') || picture.written.find(':') == 1;
    Incoming one{.id = PlaceOf(*kind.pictures, model.owner, name, LowerCase(StemOf(name))).id, .path = picture.path, .checked = {},
                 .source = (isWhole ? "" : model.source.substr(0, model.source.find_last_of("/\\") + 1)) + picture.written, .owner = model.owner};
    const auto bytes = ReadTextIfPresent(one.source, kMostSourceBytes);
    if (!bytes || !*bytes) {
        one.checked.problems.push_back(OfFile({}, {"asset.no_picture", {{"file", name}, {"at", picture.written}}}));
        return one;
    }
    one.checked = CheckPicture(**bytes);
    if (HasError(one)) {
        one.checked.problems.insert(one.checked.problems.begin(), OfFile({}, {"asset.picture_wrong", {{"file", name}}})); // which one it is
        return one;
    }
    if (AssetName(name) != name) {
        one.checked.problems.push_back(OfFile({}, {"asset.picture_named", {{"file", name}}}));
        return one;
    }
    const auto there = std::ranges::find(all_, one.path, &Asset::path);
    if (there == all_.end()) {
        std::ranges::move(PlaceProblems(one), std::back_inserter(one.checked.problems));
        return one;
    }
    one.id = there->id;
    if (const auto now = BytesOf(*there)) { // one that is gone is brought in again
        one.goesIn = false;
        one.isOther = CheckPicture(*now).bytes != one.checked.bytes;
        if (one.isOther && isNew) one.checked.problems.push_back(OfFile({}, {"asset.picture_taken", {{"name", name}}}));
    }
    return one;
}

Result<Incoming> Assets::LookAt(const Asset& instead, const std::string& file) const {
    if (!instead.isPicture && instead.kind->holds == AssetHolds::Clips) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "not of a kind that is exchanged", instead.id));
    }
    Incoming incoming{.id = instead.id, .path = instead.path, .checked = {}, .source = file, .owner = instead.owner};
    if (!instead.isPicture && instead.kind->holds == AssetHolds::Model) {
        auto looked = LookAtModel(*instead.kind, std::move(incoming), false);
        if (!looked || HasError(*looked)) return looked;
        std::ranges::move(MovesProblems(instead, looked->checked.bytes), std::back_inserter(looked->checked.problems));
        return looked;
    }
    const auto bytes = ReadText(file, kMostSourceBytes);
    if (!bytes) return Base::Err(bytes.error());
    incoming.checked = instead.isPicture ? CheckPicture(*bytes) : CheckSound(*bytes, FileNameOf(file));
    const auto now = incoming.checked.picture ? BytesOf(instead) : Result<std::string>(std::string());
    if (const auto before = now && instead.isPicture ? CheckPicture(*now).picture : std::nullopt; before && incoming.checked.picture) {
        const std::string sizes[] = {SizeOf(*before), SizeOf(*incoming.checked.picture)};
        if (sizes[0] != sizes[1]) {
            incoming.checked.problems.push_back(OfFile(instead.path, {"asset.new_size", {{"before", sizes[0]}, {"after", sizes[1]}}}, Severity::Warning));
        }
    }
    return incoming;
}

Problems Assets::MovesProblems(const Asset& model, const std::string_view after) const {
    const auto bytes = BytesOf(model);
    const auto before = bytes ? ReadModel(*bytes, model.path) : Result<ShownModel>(Base::Err(bytes.error()));
    const auto then = ReadModel(after, model.path);
    if (!before || !then) return {}; // one that is gone had nothing that moved it
    std::vector<NamedClips> clips;
    for (const Asset& one : all_) {
        const bool isOfIt = one.kind->holds == AssetHolds::Clips && std::ranges::find(one.kind->moves, model.kind->name) != one.kind->moves.end() &&
                            (one.owner.empty() || model.owner.empty() || one.owner == model.owner);
        if (!isOfIt) continue;
        const auto file = BytesOf(one);
        if (auto read = file ? ReadClips(*file) : Result<std::shared_ptr<const GYO::Engine::Model::ModelData>>(Base::Err(file.error()))) {
            clips.push_back({StemOf(one.path), std::move(*read)});
        }
    }
    return CheckMoves(*before->model, *then->model, clips);
}

Result<void> Assets::Import(const std::string_view kind, std::vector<Incoming> incoming, const Credit& credit) {
    const auto found = std::ranges::find(project_->description.assets, kind, &AssetKind::name);
    if (found == project_->description.assets.end()) return Base::Err(Error::Make(ErrorCode::Unknown, "no such kind of assets", std::string(kind)));
    if (!credit.IsWhole()) return Base::Err(NoCredit(kind));
    Step step;
    std::set<std::string> places;
    const auto add = [&](Incoming& one, const bool isPicture) -> Result<void> {
        // Its place may have been taken since it was looked at.
        const bool isRegistered = isPicture && std::ranges::find(all_, one.path, &Asset::path) != all_.end(); // and its file was gone
        if (HasError(one) || (!isRegistered && !PlaceProblems(one).empty())) return Base::Err(Cannot("there is something wrong with it", one.path));
        if (!places.insert(LowerCase(one.path)).second || step.registrations.contains(one.id)) {
            // Two models of a set are seen with one picture.
            const auto before = step.files.find(one.path);
            if (isPicture && before != step.files.end() && before->second.after == one.checked.bytes) return {};
            return Base::Err(Cannot("two would have the same name", one.path));
        }
        // One that was there, and only not registered, is there after going back too.
        auto there = FileAt(one.path);
        if (!there) return Base::Err(std::move(there).error());
        if (isRegistered && *there && **there != one.checked.bytes) return Base::Err(Cannot("there is another picture by now", one.path));
        step.files[one.path] = {std::move(*there), std::move(one.checked.bytes)};
        if (!isRegistered) step.registrations[one.id].after = Registration{{}, std::string(TypeOf(*found, isPicture)), one.path, {}};
        step.credits[one.id] = {CreditOf(one.id), credit};
        return {};
    };
    for (Incoming& one : incoming) {
        if (auto added = add(one, false); !added) return added;
        for (Incoming& picture : one.pictures) {
            if (!picture.goesIn) continue;
            if (auto added = add(picture, true); !added) return added;
        }
    }
    if (auto done = Do(std::move(step), {}); !done) return done;
    for (const Incoming& one : incoming) Remember(one);
    return {};
}

Result<void> Assets::Replace(const Asset& asset, const Incoming& incoming, const std::vector<Asset>& also, const std::optional<Credit>& credit, const std::span<const Candidate> open) {
    if (incoming.id != asset.id || HasError(incoming)) return Base::Err(Cannot("there is something wrong with it", asset.path));
    if (credit && !credit->IsWhole()) return Base::Err(NoCredit(asset.id));
    const auto same = SameAs(asset);
    if (!same) return Base::Err(same.error());
    if (!also.empty() && !asset.isPicture && asset.kind->holds == AssetHolds::Model) return Base::Err(Cannot("the others have pictures of their own", asset.id));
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
    for (const Incoming& picture : incoming.pictures) {
        if (!picture.goesIn) continue;
        auto bytes = FileAt(picture.path);
        if (!bytes) return Base::Err(std::move(bytes).error());
        step.files[picture.path] = {std::move(*bytes), picture.checked.bytes};
        const auto by = credit ? credit : CreditOf(asset.id);
        if (by && CreditOf(picture.id) != by) step.credits[picture.id] = {CreditOf(picture.id), by};
        if (std::ranges::find(all_, picture.id, &Asset::id) == all_.end()) {
            step.registrations[picture.id].after = Registration{{}, std::string(TypeOf(*asset.kind, true)), picture.path, {}};
        }
    }
    if (auto taken = TakeOutPictures(asset, incoming.pictures, step, open); !taken) return taken;
    if (!step.files.empty() || !step.credits.empty()) {
        if (auto done = Do(std::move(step), open); !done) return done;
    } // else it is that one already
    Remember(incoming);
    return {};
}

Result<void> Assets::TakeOut(const std::string& id, Step& step) const {
    for (std::size_t index = 0; index < content_.catalogs.size(); ++index) {
        for (const Catalogs::CatalogEntry& entry : content_.catalogs[index].assets) {
            if (entry.id.Text() != id) continue;
            // Going back could not register it as it was.
            if (entry.format || !entry.extra.empty()) return Base::Err(Cannot("its registration says more than the editor writes", id));
            auto bytes = FileAt(entry.path); // one that is gone is taken out of the catalog
            if (!bytes) return Base::Err(std::move(bytes).error());
            step.files[entry.path].before = std::move(*bytes);
            step.registrations[id].before = Registration{content_.manifest.catalogs[index], entry.type, entry.path, entry.settings};
            if (const auto credit = CreditOf(id)) step.credits[id].before = credit;
            return {};
        }
    }
    return Base::Err(Error::Make(ErrorCode::Unknown, "no such asset", id));
}

Result<void> Assets::TakeOutPictures(const Asset& model, const std::vector<Incoming>& staying, Step& step, const std::span<const Candidate> open) const {
    if (model.isPicture || model.kind->holds != AssetHolds::Model) return {};
    std::set<std::string, std::less<>> kept;
    for (const Incoming& one : staying) kept.insert(one.path);
    for (const Asset& one : all_) {
        if (one.id == model.id || one.isPicture || one.kind->holds != AssetHolds::Model) continue;
        const auto& its = PicturesOf(one);
        if (!its) return {}; // it may have any of them
        kept.insert(its->begin(), its->end());
    }
    for (const std::string& path : PicturesOf(model).value_or(std::vector<std::string>())) {
        const auto picture = std::ranges::find(all_, path, &Asset::path);
        if (picture == all_.end() || !picture->isPicture || kept.contains(path) || !UsesOf(picture->id, open).empty()) continue;
        if (auto taken = TakeOut(picture->id, step); !taken) return taken;
    }
    return {};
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
    if (asset.isPicture || !asset.kind->canAdd || asset.kind->holds == AssetHolds::Clips) {
        return Base::Err(Error::Make(ErrorCode::Unknown, "not of a kind that is taken out", asset.id));
    }
    Step step;
    if (auto taken = TakeOut(asset.id, step); !taken) return taken;
    if (auto taken = TakeOutPictures(asset, {}, step, open); !taken) return taken;
    return Do(std::move(step), open);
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

Result<Problems> NewlyWrong(const PendingSave::Ask& ask, const Candidate& candidate) {
    const auto now = ask({});
    if (!now) return Base::Err(now.error());
    const auto then = ask({candidate});
    if (!then) return Base::Err(then.error());
    Problems newly;
    for (const Problem& one : then->problems) {
        const bool isOld = std::ranges::any_of(now->problems, [&](const Problem& old) {
            return old.path == one.path && old.object == one.object && old.member == one.member && old.detail == one.detail;
        });
        if (!isOld && one.severity == Severity::Error) newly.push_back(one);
    }
    if (!newly.empty()) return newly;
    for (const CheckAnswer::Unread& one : then->unread) {
        if (one.path == candidate.path) newly.push_back(OfFile(one.path, {"asset.game_waits", {{"file", one.because}}}));
    }
    return newly;
}

} // namespace editor::assets
