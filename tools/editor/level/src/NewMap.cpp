#include "editor/level/NewMap.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/level/Placing.hpp"
#include "editor/level/Terrain.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using Places = std::map<std::string_view, std::string>;

// All at once: what goes in may look like a place itself.
std::string Filled(std::string_view pattern, const Places& places) {
    std::string text;
    while (!pattern.empty()) {
        const auto place = std::ranges::find_if(places, [&](const auto& one) { return pattern.starts_with(one.first); });
        text += place == places.end() ? std::string(1, pattern.front()) : place->second;
        pattern.remove_prefix(place == places.end() ? 1 : place->first.size());
    }
    return text;
}

// values: what stands for a whole text, as JSON.
void WriteFilled(Json::Writer& writer, const Json::Value& value, const Places& texts, const Places& values) {
    if (const auto object = value.AsObject()) {
        writer.BeginObject();
        for (const Json::Member member : *object) {
            writer.Key(member.key);
            WriteFilled(writer, member.value, texts, values);
        }
        writer.EndObject();
    } else if (const auto list = value.AsArray()) {
        writer.BeginArray();
        for (const Json::Value one : *list) WriteFilled(writer, one, texts, values);
        writer.EndArray();
    } else if (const auto text = value.AsString()) {
        const auto whole = values.find(*text);
        if (whole == values.end()) return writer.String(Filled(*text, texts));
        const auto document = Json::Parse(whole->second);
        Json::WriteValue(writer, document->Root()); // of numbers, written below
    } else {
        Json::WriteValue(writer, value);
    }
}

// The compact text as a file has it.
Result<std::string> Laid(const std::string& text, const std::string& path) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(detail::Invalid("not JSON", Base::CauseDetail(document.error(), path)));
    return detail::FileText(document->Root());
}

// Four about the middle, 2 m from the next, looking at it.
std::string SpawnsIn(const NewMapRequest& asked) {
    constexpr std::array<std::pair<double, double>, 4> kFromMiddle{{{-1, -1}, {1, 1}, {1, -1}, {-1, 1}}};
    std::string text;
    Json::Writer writer(text);
    writer.BeginArray();
    for (const auto& [x, z] : kFromMiddle) {
        const Placement place = AsWritten(Placement{{asked.width / 2.0 + x, 0, asked.depth / 2.0 + z}, std::atan2(-x, -z)});
        writer.BeginObject();
        writer.Key("position");
        writer.BeginArray();
        for (const double number : place.at) writer.Double(number);
        writer.EndArray();
        writer.Key("yaw");
        writer.Double(*place.yaw);
        writer.EndObject();
    }
    writer.EndArray();
    GYO_ASSERT(writer.Finish().has_value());
    return text;
}

bool IsId(const std::string& id) {
    const auto fits = [](const char one) { return (one >= 'a' && one <= 'z') || (one >= '0' && one <= '9') || one == '_'; };
    return !id.empty() && id.size() <= kMostIdBytes && std::ranges::all_of(id, fits);
}

// No file can be called so there, whatever its end.
bool IsWindowsOwn(const std::string& id) {
    constexpr std::array<std::string_view, 4> kNames{"con", "prn", "aux", "nul"};
    const bool isNumbered = id.size() == 4 && (id.starts_with("com") || id.starts_with("lpt")) && id[3] >= '1' && id[3] <= '9';
    return isNumbered || std::ranges::find(kNames, id) != kNames.end();
}

Problems WrongWithAsked(const NewMapRequest& asked) {
    Problems wrong;
    const auto add = [&](Phrase phrase) { wrong.push_back({.message = std::move(phrase)}); };
    if (!IsId(asked.id)) add({"new_map.not_an_id", {{"most", std::to_string(kMostIdBytes)}}});
    else if (IsWindowsOwn(asked.id)) add({"new_map.windows_own", {{"id", asked.id}}});
    if (asked.name.empty()) add({"new_map.no_name", {}});
    for (const std::uint32_t size : {asked.width, asked.depth}) {
        if (size >= kLeastSize && size <= kMostSize) continue;
        add({"new_map.size", {{"least", std::to_string(kLeastSize)}, {"most", std::to_string(kMostSize)}}});
        break;
    }
    return wrong;
}

// A list of the game's files, and as it would be without the one when it names it, or else with it at its end.
struct List final {
    bool names = false;
    std::string otherwise;
};

Result<List> ReadList(const Project& project, const NewMap::File& file, const std::string& path) {
    const auto text = ReadText(project.PathOf(file.index));
    if (!text) return Base::Err(text.error());
    const auto document = Json::Parse(*text);
    const auto root = document ? document->Root().AsObject() : Json::JsonResult<Json::ObjectView>(Base::Err(document.error()));
    if (!root) return Base::Err(detail::Invalid("not a JSON object", Base::CauseDetail(root.error(), file.index)));
    const auto names = detail::RequireArray(*root, file.member, file.index);
    if (!names) return Base::Err(names.error());
    const std::string name = path.substr(file.index.rfind('/') + 1); // in that folder, or the description is not read
    std::size_t at = 0;
    for (const Json::Value one : *names) {
        if (const auto there = one.AsString(); there && *there == name) break;
        ++at;
    }
    const bool isThere = at < names->Size();
    const std::string quoted = detail::Quoted(name);
    const auto otherwise = detail::WithMember(*text, detail::JoinPlace(file.member, at), isThere ? std::nullopt : std::optional<std::string_view>(quoted));
    if (!otherwise) return Base::Err(otherwise.error());
    auto laid = Laid(*otherwise, file.index);
    if (!laid) return Base::Err(std::move(laid).error());
    return List{isThere, std::move(*laid)};
}

// Whether a file is still about the one map it was made for: wherever it was made with the id it has it, and the lists
// with the id in them have as many entries. made: what it was made of.
bool IsOfOneMap(const Json::Value& made, const Json::Value& now, const std::string& id) {
    const auto hasId = [](const Json::Value& value) { return detail::TextOf(value).find("{id}") != std::string::npos; };
    if (!hasId(made)) return true;
    if (const auto text = made.AsString()) {
        const auto there = now.AsString();
        return there && *there == WithId(std::string(*text), id);
    }
    if (const auto list = made.AsArray()) {
        const auto there = now.AsArray();
        if (!there || there->Size() != list->Size()) return false;
        auto other = there->begin();
        for (const Json::Value one : *list) {
            if (!IsOfOneMap(one, *other, id)) return false;
            ++other;
        }
        return true;
    }
    const auto object = made.AsObject();
    const auto there = now.AsObject();
    if (!object || !there) return false;
    for (const Json::Member member : *object) {
        const auto value = there->Find(member.key);
        if (value ? !IsOfOneMap(member.value, *value, id) : hasId(member.value)) return false;
    }
    return true;
}

// Working one out.
class Planner final {
public:
    Planner(const Project& project, const Workspace& workspace, const NewMapRequest& asked)
        : project_(project), workspace_(workspace), how_(*project.description.newMap), asked_(asked), source_(WithId(how_.terrain.source, asked.id)),
          baked_(WithId(how_.terrain.folder, asked.id)) {}

    Result<MapPlan> Plan(const PendingSave::Ask& ask) {
        if (Problems wrong = WrongWithAsked(asked_); !wrong.empty()) return No(std::move(wrong));
        if (const auto drafts = DraftsOf(workspace_, ListsOfMaps(how_)); !drafts.empty()) return No({SaveFirst(drafts)});
        const auto sources = FilesUnder(project_.PathOf(source_));
        std::vector<const NewMap::File*> missing; // the lists that lack it, by their files
        bool isListed = false; // among the game's maps
        for (const NewMap::File& file : how_.files) {
            if (file.index.empty()) continue;
            if (auto read = See(file.index); !read) return Base::Err(std::move(read).error());
            auto list = ReadList(project_, file, PathOf(file));
            if (!list) return Base::Err(std::move(list).error());
            if (file.index == project_.description.maps) isListed = list->names;
            if (list->names) continue;
            missing.push_back(&file);
            change_.lists.push_back({file.index, std::move(list->otherwise)});
        }
        const bool isBegun = !sources.empty();
        if (isListed && isBegun && !missing.empty()) {
            std::vector<std::string> lists;
            for (const NewMap::File* const file : missing) {
                if (auto written = Write(*file); !written) return Base::Err(std::move(written).error());
                lists.push_back(file->index);
            }
            change_.done = {"new_map.finished", {{"map", asked_.id}, {"files", Listed(lists)}}};
            return Asked(ask);
        }
        if (isBegun && !isListed) {
            for (const NewMap::File& file : how_.files) going_.push_back(&file);
            if (auto set = SetAside(sources); !set) return Base::Err(std::move(set).error());
        }
        const auto taken = TakenBy();
        if (!taken) return Base::Err(taken.error());
        if (!taken->empty()) return No({{.message = Phrase{"new_map.taken", {{"id", asked_.id}, {"by", *taken}}}}});

        auto terrain = FlatTerrain(how_.terrain, asked_.id, asked_.width, asked_.depth);
        if (!terrain) return Base::Err(std::move(terrain).error());
        terrain->baked.insert(terrain->baked.begin(), std::move(terrain->source));
        for (SavePlan::Write& write : terrain->baked) {
            if (auto seen = See(write.path); !seen) return Base::Err(std::move(seen).error());
            change_.files.push_back(std::move(write));
        }
        change_.registrations = std::move(terrain->registrations);
        const std::size_t ofTerrain = change_.files.size();
        for (const NewMap::File& file : how_.files) {
            if (auto written = Write(file); !written) return Base::Err(std::move(written).error());
        }
        change_.done = {left_.empty() ? "new_map.made" : "new_map.made_over", {{"map", asked_.id}, {"folder", change_.removed}}};
        // The ground is none of the files the game is asked about; it was read back already.
        return Asked(ask, ofTerrain);
    }

    Result<MapPlan> PlanRemoval(const std::span<const Candidate> open, const PendingSave::Ask& ask) {
        const auto blocks = IsId(asked_.id) ? VersionOfFile(project_.PathOf(SourceOf(how_.terrain, asked_.id))) : Result<FileVersion>(FileVersion{});
        if (!blocks) return Base::Err(blocks.error());
        if (!*blocks) return No({{.message = Phrase{"remove_map.not_from_here", {{"map", asked_.id}}}}});
        if (const auto drafts = DraftsOf(workspace_, ListsOfMaps(how_)); !drafts.empty()) return No({SaveFirst(drafts)});
        std::vector<std::string> stays;
        for (const NewMap::File& file : how_.files) {
            if (!file.index.empty()) {
                if (auto read = See(file.index); !read) return Base::Err(std::move(read).error());
                auto list = ReadList(project_, file, PathOf(file));
                if (!list) return Base::Err(std::move(list).error());
                if (list->names && file.index != project_.description.maps) {
                    const auto goes = GoesAlong(file, open);
                    if (!goes) return Base::Err(goes.error());
                    if (!*goes) {
                        stays.push_back(PathOf(file));
                        continue;
                    }
                }
                // The other way round than it came: what leads to the map goes before it.
                if (list->names) change_.unlisted.insert(change_.unlisted.begin(), {file.index, std::move(list->otherwise)});
            }
            going_.push_back(&file);
        }
        if (auto set = SetAside(FilesUnder(project_.PathOf(source_))); !set) return Base::Err(std::move(set).error());
        change_.done = {stays.empty() ? "remove_map.done" : "remove_map.done_but", {{"map", asked_.id}, {"folder", change_.removed}, {"files", Listed(stays)}}};
        return Asked(ask);
    }

private:
    static MapPlan No(Problems problems) { return {{}, std::move(problems)}; }

    [[nodiscard]] std::string PathOf(const NewMap::File& file) const { return WithId(file.path, asked_.id); }

    Result<void> See(const std::string& path) {
        auto version = VersionOfFile(project_.PathOf(path));
        if (!version) return Base::Err(std::move(version).error());
        change_.there.insert_or_assign(path, *version);
        return {};
    }

    Result<void> Write(const NewMap::File& file) {
        const std::string path = PathOf(file);
        if (auto seen = See(path); !seen) return seen;
        const auto content = Json::Parse(file.content);
        if (!content) return Base::Err(detail::Invalid("not JSON", Base::CauseDetail(content.error(), path)));
        std::string text;
        Json::Writer writer(text);
        WriteFilled(writer, content->Root(), {{"{id}", asked_.id}, {"{name}", asked_.name}},
                    {{"{width}", std::to_string(asked_.width)}, {"{depth}", std::to_string(asked_.depth)}, {"{spawns}", SpawnsIn(asked_)}});
        // What was typed may be no text at all.
        if (auto finished = writer.Finish(); !finished) return Base::Err(detail::Invalid("cannot be written", Base::CauseDetail(finished.error(), path)));
        auto laid = Laid(text, path);
        if (!laid) return Base::Err(std::move(laid).error());
        change_.files.push_back({path, std::move(*laid)});
        change_.registrations.push_back({WithId(file.registerId, asked_.id), file.registerType, path});
        return {};
    }

    // As it was last left, in the window, as a draft or in the game.
    Result<bool> GoesAlong(const NewMap::File& file, const std::span<const Candidate> open) const {
        const std::string path = PathOf(file);
        std::optional<std::string> text;
        if (const auto one = std::ranges::find(open, path, &Candidate::path); one != open.end()) text = one->text;
        if (!text) {
            const auto draft = workspace_.Read(KeptKind::Draft, path);
            if (!draft) return Base::Err(draft.error());
            if (*draft) text = (*draft)->text;
        }
        if (!text) {
            auto there = ReadTextIfPresent(project_.PathOf(path));
            if (!there) return Base::Err(std::move(there).error());
            text = std::move(*there);
        }
        const auto made = Json::Parse(file.content);
        const auto now = Json::Parse(text.value_or(""));
        return made && now && IsOfOneMap(made->Root(), now->Root(), asked_.id);
    }

    // The files of going_, and the ground.
    Result<void> SetAside(const std::vector<std::string>& sources) {
        std::string& to = change_.removed = workspace_.RemovedFolder() + "/" + asked_.id;
        for (int more = 2; !FilesUnder(to).empty(); ++more) to = workspace_.RemovedFolder() + "/" + asked_.id + "-" + std::to_string(more);
        const auto move = [&](const std::string& path) -> Result<void> {
            if (auto seen = See(path); !seen) return seen;
            if (!change_.there.at(path)) return {};
            left_.insert(path);
            change_.aside.push_back({project_.PathOf(path), to + "/" + path});
            return {};
        };
        for (const NewMap::File* const file : going_) {
            change_.gone.push_back(PathOf(*file));
            if (auto moved = move(change_.gone.back()); !moved) return moved;
        }
        for (const std::string& file : FilesUnder(project_.PathOf(baked_))) {
            if (auto moved = move(baked_ + "/" + file); !moved) return moved;
        }
        // How its surfaces to walk on are baked; the next map of the id would be baked by it.
        if (auto moved = move(source_ + ".nav.json"); !moved) return moved;
        // Last: they say that there is something left, the one a map is removed by longest.
        const std::string blocks = SourceOf(how_.terrain, asked_.id);
        for (const std::string& file : sources) {
            if (source_ + "/" + file == blocks) continue;
            if (auto moved = move(source_ + "/" + file); !moved) return moved;
        }
        if (auto moved = move(blocks); !moved) return moved;
        auto catalogs = Asset::ReadContent(project_.content);
        if (!catalogs) return Base::Err(detail::Invalid("the asset catalog cannot be read", Base::Describe(catalogs.error())));
        for (const Asset::Catalog& catalog : catalogs->catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) {
                if (IsLeft(entry.path)) change_.deregistered.push_back(entry.id.Text());
            }
        }
        return {};
    }

    // Also one whose file is gone already.
    [[nodiscard]] bool IsLeft(const std::string& path) const {
        return path.starts_with(baked_ + "/") || std::ranges::find(change_.gone, path) != change_.gone.end();
    }

    // What has the id, or a file or an id that goes with it, but for what is left of this one. Empty: nothing.
    Result<std::string> TakenBy() {
        // A map is not always called as its file is.
        for (const MapEntry& map : project_.maps) {
            if (map.id == asked_.id) return map.file;
        }
        std::set<std::string> ids{WithId(how_.terrain.map, asked_.id)};
        for (const NewMap::File& file : how_.files) {
            ids.insert(WithId(file.registerId, asked_.id));
            const std::string path = PathOf(file);
            const auto there = VersionOfFile(project_.PathOf(path));
            if (!there) return Base::Err(there.error());
            if (*there && !left_.contains(path)) return path;
        }
        for (const std::string& folder : {baked_, source_}) {
            for (const std::string& file : FilesUnder(project_.PathOf(folder))) {
                if (!left_.contains(folder + "/" + file)) return folder + "/" + file;
            }
        }
        for (const std::string& id : ids) {
            const auto path = project_.PathOfId(id);
            if (path && std::ranges::find(change_.deregistered, id) == change_.deregistered.end()) return id;
        }
        return std::string();
    }

    Result<MapPlan> Asked(const PendingSave::Ask& ask, const std::size_t ofTerrain = 0) {
        MapChange about;
        about.files.assign(change_.files.begin() + static_cast<std::ptrdiff_t>(ofTerrain), change_.files.end());
        about.lists = change_.lists;
        about.unlisted = change_.unlisted;
        auto wrong = WrongWith(about, ask);
        if (!wrong) return Base::Err(std::move(wrong).error());
        if (!wrong->empty()) return MapPlan{{}, std::move(*wrong), true};
        return MapPlan{std::move(change_), {}};
    }

    const Project& project_;
    const Workspace& workspace_;
    const NewMap& how_;
    const NewMapRequest& asked_;
    std::string source_; // the folders
    std::string baked_;
    std::set<std::string, std::less<>> left_; // content paths that are set aside
    std::vector<const NewMap::File*> going_; // those of the map that are
    MapChange change_;
};

} // namespace

std::vector<std::string> ListsOfMaps(const NewMap& how) {
    std::vector<std::string> lists;
    for (const NewMap::File& file : how.files) {
        if (!file.index.empty()) lists.push_back(file.index);
    }
    return lists;
}

Result<MapPlan> PlanNewMap(const Project& project, const Workspace& workspace, const NewMapRequest& asked, const PendingSave::Ask& ask) {
    return Planner(project, workspace, asked).Plan(ask);
}

Result<MapPlan> PlanRemoveMap(const Project& project, const Workspace& workspace, const std::string& id, const std::span<const Candidate> open,
                              const PendingSave::Ask& ask) {
    const NewMapRequest asked{.id = id, .name = {}};
    return Planner(project, workspace, asked).PlanRemoval(open, ask);
}

} // namespace editor::level
