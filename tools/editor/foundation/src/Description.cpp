#include "editor/foundation/Description.hpp"

#include "editor/foundation/Values.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <set>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using detail::Invalid;
using detail::Join;

constexpr std::pair<std::string_view, FieldType> kTypes[] = {
    {"number", FieldType::Number},     {"integer", FieldType::Integer},     {"angle", FieldType::Angle},
    {"boolean", FieldType::Boolean},   {"text", FieldType::Text},           {"id", FieldType::Id},
    {"choice", FieldType::Choice},     {"position", FieldType::Position},   {"size", FieldType::Size},
    {"color", FieldType::Color},       {"reference", FieldType::Reference}, {"group", FieldType::Group},
    {"list", FieldType::List},         {"one_of", FieldType::OneOf},        {"span", FieldType::Span},
    {"line", FieldType::Line},         {"mark", FieldType::Mark},
};

constexpr std::string_view kIdPlace = "{id}";
constexpr std::string_view kOwnerPlace = "{owner}";
constexpr std::string_view kFilePlace = "{file}";
constexpr std::string_view kNamePlace = "{name}";
constexpr std::uint64_t kMostDecimals = 9;

template <class Fields> // const or not
auto* FindIn(Fields& fields, const std::string_view name) {
    const auto found = std::ranges::find(fields, name, &Field::name);
    return found == fields.end() ? nullptr : &*found;
}

// It is there in every one, whatever the others hold.
bool IsAlways(const Field& field) { return !field.optional && field.when.empty(); }

// Where it leads is not known yet.
std::vector<Step> WayOf(const std::string& text) {
    std::vector<Step> way;
    for (std::size_t from = 0, dot = 0; dot != std::string::npos; from = dot + 1) {
        dot = text.find('.', from);
        way.push_back({text.substr(from, dot == std::string::npos ? dot : dot - from), {}});
    }
    return way;
}

// One this editor only shows: nothing is said about it, not even that it is missing.
void MakeRaw(Field& field) {
    Field raw;
    raw.name = std::move(field.name);
    raw.label = std::move(field.label);
    raw.help = std::move(field.help);
    raw.optional = true;
    field = std::move(raw);
}

// Reading one description; the first thing wrong ends it.
class Reader final {
public:
    Result<Description> Read(const Json::ObjectView& root) {
        for (const auto& [key, into] : {std::pair{"product", &result_.product}, std::pair{"title", &result_.title},
                                        std::pair{"content", &result_.content}, std::pair{"maps", &result_.maps}}) {
            if (auto read = Text(root, key, "", *into); !read) return Base::Err(std::move(read).error());
        }
        if (!NamesTheSameEverywhere(result_.content)) {
            return Base::Err(Invalid("content is not relative to the project folder", "content"));
        }
        // It names the game's build and the editor's own folder for it.
        if (!GYO::Engine::Asset::IsRelativeContentPath(result_.product) || result_.product.find('/') != std::string::npos) {
            return Base::Err(Invalid("not a name a folder can have", "product"));
        }
        if (auto read = ContentPath(result_.maps, "maps"); !read) return Base::Err(std::move(read).error());
        if (auto read = Player(root); !read) return Base::Err(std::move(read).error());
        if (auto read = Lists(root); !read) return Base::Err(std::move(read).error());
        if (auto read = Records(root); !read) return Base::Err(std::move(read).error());
        if (auto read = ReadSoundGroups(root); !read) return Base::Err(std::move(read).error());
        const auto placeable = detail::RequireArray(root, "placeable", "");
        if (!placeable) return Base::Err(placeable.error());
        for (const Json::Value value : *placeable) {
            if (auto read = ReadKind(value); !read) return Base::Err(std::move(read).error());
        }
        if (auto good = Resolve(); !good) return Base::Err(std::move(good).error());
        if (auto read = Assets(root); !read) return Base::Err(std::move(read).error());
        if (auto read = ReadNewMap(root); !read) return Base::Err(std::move(read).error());
        return std::move(result_);
    }

private:
    static Result<void> Text(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                             std::string& into) {
        auto text = detail::RequireString(object, key, where);
        if (!text) return Base::Err(std::move(text).error());
        into = std::move(*text);
        return {};
    }

    static Result<void> ContentPath(const std::string& path, const std::string& where) {
        if (GYO::Engine::Asset::IsRelativeContentPath(path)) return {};
        return Base::Err(Invalid("not a path under the content root", where));
    }

    // content may leave the project's folder ("../../assets/x"), but starts from it on every platform.
    static bool NamesTheSameEverywhere(const std::string& reference) {
        return !reference.starts_with('/') && reference.find_first_of("\\:") == std::string::npos;
    }

    // A text for people: none in either language is not read; in one, it is noted.
    Result<LocalText> Label(const Json::ObjectView& object, const std::string_view key, const std::string& where,
                            const bool required) {
        const auto value = object.Find(key);
        if (!value && !required) return LocalText{};
        LocalText text = value ? detail::LocalTextOf(*value) : LocalText{};
        if (text.Empty()) return Base::Err(Invalid("a text in no language", Join(where, key)));
        if (text.ja.empty() || text.en.empty()) {
            result_.untranslated.push_back(Join(where, key) + (text.ja.empty() ? ".ja" : ".en"));
        }
        return text;
    }

    Result<void> Player(const Json::ObjectView& root) {
        const auto player = detail::RequireObject(root, "player", "");
        if (!player) return Base::Err(player.error());
        for (const auto& [key, into] : {std::pair{"file", &result_.player.file}, std::pair{"height", &result_.player.height},
                                        std::pair{"radius", &result_.player.radius}}) {
            if (auto read = Text(*player, key, "player", *into); !read) return read;
        }
        return ContentPath(result_.player.file, "player.file");
    }

    Result<void> Lists(const Json::ObjectView& root) {
        const auto lists = detail::RequireObject(root, "lists", "");
        if (!lists) return Base::Err(lists.error());
        for (const Json::Member member : *lists) {
            ListSource list;
            list.name = member.key;
            const std::string where = Join("lists", list.name);
            const auto object = member.value.AsObject();
            if (!object) return Base::Err(Invalid("not an object", where));
            auto label = Label(*object, "label", where, true);
            if (!label) return Base::Err(std::move(label).error());
            list.label = std::move(*label);
            if (object->Find("catalog_type")) {
                if (object->Find("index")) return Base::Err(Invalid("has both index and catalog_type", where));
                if (auto read = Text(*object, "catalog_type", where, list.catalogType); !read) return read;
                if (object->Find("asset_kind")) {
                    if (auto read = Strings(*object, "asset_kind", where, list.assetKinds); !read) return read;
                    if (list.assetKinds.empty()) return Base::Err(Invalid("a list of no kind of assets", where));
                }
            } else {
                if (object->Find("asset_kind")) return Base::Err(Invalid("has asset_kind without catalog_type", where));
                if (auto read = Text(*object, "index", where, list.index); !read) return read;
                if (auto read = Text(*object, "member", where, list.member); !read) return read;
                if (auto read = ContentPath(list.index, Join(where, "index")); !read) return read;
            }
            result_.lists.push_back(std::move(list));
        }
        return {};
    }

    // Their names first: a reference may be to one written after it.
    Result<void> Records(const Json::ObjectView& root) {
        if (!root.Find("records")) return {};
        const auto records = detail::RequireArray(root, "records", "");
        if (!records) return Base::Err(records.error());
        std::vector<Json::ObjectView> read;
        for (const Json::Value value : *records) {
            const auto object = value.AsObject();
            if (!object) return Base::Err(Invalid("not an object", "records"));
            RecordKind record;
            if (auto text = Text(*object, "name", "records", record.name); !text) return text;
            if (leftOut_.contains(record.name) || result_.FindRecord(record.name) != nullptr) {
                return Base::Err(Invalid("a kind of data is written twice", record.name));
            }
            const auto files = detail::RequireObject(*object, "files", record.name);
            if (!files) return Base::Err(files.error());
            std::optional<std::string> order;
            if (auto text = detail::Optional(*object, "order", record.name, order); !text) return text;
            // A way of keeping them that came after this editor.
            if ((!files->Find("index") && !files->Find("file")) || (order && *order != "referenced_first")) {
                leftOut_.insert(record.name);
                continue;
            }
            record.referencedFirst = order.has_value();
            if (auto flag = detail::Optional(*object, "page", record.name, record.hasPage); !flag) return flag;
            if (object->Find("id")) {
                if (auto text = Text(*object, "id", record.name, record.id); !text) return text;
            }
            if (auto text = Files(*files, record); !text) return text;
            result_.records.push_back(std::move(record));
            read.push_back(*object);
        }
        for (std::size_t index = 0; index < read.size(); ++index) {
            if (auto record = ReadRecord(read[index], result_.records[index]); !record) return record;
        }
        return {};
    }

    Result<void> Files(const Json::ObjectView& files, RecordKind& record) {
        const std::string where = Join(record.name, "files");
        if (files.Find("file")) return OneFile(files, record, where);
        if (auto read = Text(files, "index", where, record.index); !read) return read;
        if (auto read = Text(files, "member", where, record.member); !read) return read;
        if (auto read = ContentPath(record.index, Join(where, "index")); !read) return read;
        const auto list = std::ranges::find(result_.lists, record.name, &ListSource::name);
        if (list != result_.lists.end() && (list->index != record.index || list->member != record.member)) {
            return Base::Err(Invalid("the list of the same name is of other files", where));
        }
        std::optional<std::string> newFile;
        if (auto read = detail::Optional(files, "new", where, newFile); !read) return read;
        if (!newFile) return {};
        const std::string folder = record.index.substr(0, record.index.rfind('/') + 1);
        if (!newFile->starts_with(folder) || newFile->find(kIdPlace) == std::string::npos) {
            return Base::Err(Invalid("a new one needs a file of its own in the index's folder", Join(where, "new")));
        }
        record.newFile = std::move(*newFile);
        return ContentPath(record.newFile, Join(where, "new"));
    }

    // Nothing tells one from others, or refers to one, where there is one.
    Result<void> OneFile(const Json::ObjectView& files, RecordKind& record, const std::string& where) const {
        if (auto read = Text(files, "file", where, record.file); !read) return read;
        if (files.Find("index") || files.Find("new")) return Base::Err(Invalid("has both one file and an index", where));
        if (record.referencedFirst || !record.id.empty()) return Base::Err(Invalid("the one file there is needs no id and no order", record.name));
        if (std::ranges::find(result_.lists, record.name, &ListSource::name) != result_.lists.end()) {
            return Base::Err(Invalid("the list of the same name is of other files", where));
        }
        return ContentPath(record.file, Join(where, "file"));
    }

    Result<void> ReadSoundGroups(const Json::ObjectView& root) {
        if (!root.Find("sound_groups")) return {};
        const std::string where = "sound_groups";
        const auto object = detail::RequireObject(root, where, "");
        if (!object) return Base::Err(object.error());
        SoundGroups groups;
        if (auto read = Text(*object, "record", where, groups.record); !read) return read;
        if (auto read = Text(*object, "field", where, groups.field); !read) return read;
        if (leftOut_.contains(groups.record)) return {};
        const RecordKind* const record = result_.FindRecord(groups.record);
        const Field* const field = record != nullptr && record->IsOneFile() ? FindIn(record->fields, groups.field) : nullptr;
        if (field != nullptr && field->type == FieldType::Raw) return {};
        if (field == nullptr || field->type != FieldType::Group) return Base::Err(Invalid("not a group of the one file of a kind", where));
        result_.soundGroups = std::move(groups);
        return {};
    }

    // What each map has one of: without {id} the second would take the first one's.
    static Result<void> OfEachMap(const Json::ObjectView& object, const std::string_view key, const std::string& where, std::string& into) {
        if (auto read = Text(object, key, where, into); !read) return read;
        if (into.find(kIdPlace) == std::string::npos) return Base::Err(Invalid("has no {id}", Join(where, key)));
        return {};
    }

    static Result<void> FileOfEachMap(const Json::ObjectView& object, const std::string_view key, const std::string& where, std::string& into) {
        auto read = OfEachMap(object, key, where, into);
        return read ? ContentPath(into, Join(where, key)) : read;
    }

    static Result<NewMap::File> FileOfNewMap(const Json::Value& value, const std::string& where) {
        const auto object = value.AsObject();
        if (!object) return Base::Err(Invalid("not an object", where));
        NewMap::File file;
        if (auto read = FileOfEachMap(*object, "path", where, file.path); !read) return Base::Err(std::move(read).error());
        const auto how = detail::RequireObject(*object, "register", where);
        if (!how) return Base::Err(how.error());
        if (auto read = Text(*how, "type", Join(where, "register"), file.registerType); !read) return Base::Err(std::move(read).error());
        if (auto read = OfEachMap(*how, "id", Join(where, "register"), file.registerId); !read) return Base::Err(std::move(read).error());
        if (object->Find("index")) {
            const std::string at = Join(where, "index");
            const auto index = detail::RequireObject(*object, "index", where);
            if (!index) return Base::Err(index.error());
            if (auto read = Text(*index, "file", at, file.index); !read) return Base::Err(std::move(read).error());
            if (auto read = ContentPath(file.index, Join(at, "file")); !read) return Base::Err(std::move(read).error());
            if (auto read = Text(*index, "member", at, file.member); !read) return Base::Err(std::move(read).error());
            // It is listed by its name from there.
            if (!file.path.starts_with(file.index.substr(0, file.index.rfind('/') + 1))) return Base::Err(Invalid("not in the index's folder", Join(where, "path")));
        }
        if (const auto content = detail::RequireObject(*object, "content", where); !content) return Base::Err(content.error());
        file.content = detail::TextOf(*object->Find("content"));
        return file;
    }

    Result<void> ReadNewMap(const Json::ObjectView& root) {
        if (!root.Find("new_map")) return {};
        const auto object = detail::RequireObject(root, "new_map", "");
        if (!object) return Base::Err(object.error());
        const auto files = detail::RequireArray(*object, "files", "new_map");
        if (!files) return Base::Err(files.error());
        NewMap made;
        for (const Json::Value value : *files) {
            auto file = FileOfNewMap(value, detail::JoinPlace("new_map.files", made.files.size()));
            if (!file) return Base::Err(std::move(file).error());
            made.files.push_back(std::move(*file));
        }
        const std::string where = "new_map.terrain";
        const auto terrain = detail::RequireObject(*object, "terrain", "new_map");
        if (!terrain) return Base::Err(terrain.error());
        if (auto read = OfEachMap(*terrain, "map", where, made.terrain.map); !read) return read;
        if (auto read = OfEachMap(*terrain, "region", where, made.terrain.region); !read) return read;
        if (made.terrain.region.find(kFilePlace) == std::string::npos) return Base::Err(Invalid("has no {file}", Join(where, "region")));
        if (auto read = FileOfEachMap(*terrain, "folder", where, made.terrain.folder); !read) return read;
        if (auto read = FileOfEachMap(*terrain, "source", where, made.terrain.source); !read) return read;
        std::optional<double> cell;
        if (auto read = detail::Optional(*terrain, "cell", where, cell); !read) return read;
        if (!cell || *cell <= 0) return Base::Err(Invalid("not a size of a cell", Join(where, "cell")));
        made.terrain.cell = *cell;
        result_.newMap = std::move(made);
        return {};
    }

    Result<void> ReadRecord(const Json::ObjectView& object, RecordKind& record) {
        const std::string& where = record.name;
        auto label = Label(object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        record.label = std::move(*label);
        auto fields = Fields(object, where);
        if (!fields) return Base::Err(std::move(fields).error());
        record.fields = std::move(*fields);
        if (object.Find("title")) {
            if (auto read = Text(object, "title", where, record.title); !read) return read;
        }
        if (!record.id.empty()) {
            const Field* id = FindIn(record.fields, record.id);
            if (id == nullptr || id->type != FieldType::Id || !IsAlways(*id)) return Base::Err(Invalid("not an id every one has", Join(where, "id")));
        }
        if (object.Find("title_of")) {
            const auto of = detail::RequireObject(object, "title_of", where);
            if (!of) return Base::Err(of.error());
            if (!record.title.empty()) return Base::Err(Invalid("has both title and title_of", where));
            record.titleOf.emplace();
            if (auto read = Text(*of, "record", Join(where, "title_of"), record.titleOf->record); !read) return read;
            if (auto read = Text(*of, "field", Join(where, "title_of"), record.titleOf->field); !read) return read;
        }
        if (object.Find("register")) {
            const auto how = detail::RequireObject(object, "register", where);
            if (!how) return Base::Err(how.error());
            if (auto read = Text(*how, "type", Join(where, "register"), record.registerType); !read) return read;
            if (auto read = Text(*how, "id", Join(where, "register"), record.registerId); !read) return read;
            if (record.registerId.find(kIdPlace) == std::string::npos) {
                return Base::Err(Invalid("every one would be registered as the same", Join(where, "register.id")));
            }
        }
        if (!record.newFile.empty() && (record.id.empty() || record.registerId.empty())) {
            return Base::Err(Invalid("a new one needs id and register", Join(where, "files.new")));
        }
        return {};
    }

    // Its name for people comes from a field that is one, or that refers to it. None from what this editor does not know.
    Result<void> ResolveTitle(RecordKind& record) const {
        if (!record.title.empty()) {
            const Field* title = FindIn(record.fields, record.title);
            if (title != nullptr && title->type == FieldType::Raw) {
                record.title.clear();
            } else if (title == nullptr || (title->type != FieldType::Text && title->type != FieldType::Line)) {
                return Base::Err(Invalid("not a text", Join(record.name, "title")));
            }
        }
        if (!record.titleOf) return {};
        const RecordKind* of = result_.FindRecord(record.titleOf->record);
        const Field* field = of == nullptr ? nullptr : FindIn(of->fields, record.titleOf->field);
        if (leftOut_.contains(record.titleOf->record) || (field != nullptr && field->type == FieldType::Raw)) {
            record.titleOf.reset();
        } else if (field == nullptr || field->type != FieldType::Reference || field->list != record.name) {
            return Base::Err(Invalid("names no field that refers to it", Join(record.name, "title_of")));
        }
        return {};
    }

    // Finds where the fields' when leads; one that goes through what this editor does not know becomes Raw. True when one
    // did: another's way may go through it. beside are the fields of the same object that are not in fields, those a
    // OneOf's cases share.
    Result<bool> ResolveWhens(std::vector<Field>& fields, const std::string& parent, const std::vector<Field>* const beside) {
        bool hasChanged = false;
        for (Field& field : fields) {
            const std::string where = Join(parent, field.name);
            if (!field.when.empty()) {
                const auto isKnown = ResolveWay(field.when, fields, beside, Join(where, "when"));
                if (!isKnown) return Base::Err(isKnown.error());
                if (*isKnown == nullptr) MakeRaw(field);
                hasChanged |= *isKnown == nullptr;
            }
            const auto within = ResolveWhens(field.fields, where, nullptr);
            if (!within) return within;
            hasChanged |= *within;
            for (Case& one : field.cases) {
                const auto also = ResolveWhens(one.fields, where, &field.fields);
                if (!also) return also;
                hasChanged |= *also;
            }
        }
        return hasChanged;
    }

    // What leads from one kind to another, when all are there; then what depends on where it leads.
    Result<void> Resolve() {
        for (bool isDone = false; !isDone;) {
            isDone = true;
            for (RecordKind& record : result_.records) {
                const auto hasChanged = ResolveWhens(record.fields, record.name, nullptr);
                if (!hasChanged) return Base::Err(hasChanged.error());
                isDone &= !*hasChanged;
            }
            for (Kind& kind : result_.kinds) {
                const auto hasChanged = ResolveWhens(kind.fields, kind.kind, nullptr);
                if (!hasChanged) return Base::Err(hasChanged.error());
                isDone &= !*hasChanged;
            }
        }
        for (RecordKind& record : result_.records) {
            if (auto good = ResolveTitle(record); !good) return good;
            if (auto good = CheckInitials(record.fields, record.name); !good) return good;
        }
        for (Kind& kind : result_.kinds) {
            if (kind.route) {
                if (auto good = ResolveRoute(kind); !good) return good;
            }
            if (auto good = CheckInitials(kind.fields, kind.kind); !good) return good;
        }
        return {};
    }

    static Result<void> CheckInitials(const std::vector<Field>& fields, const std::string& parent) {
        for (const Field& field : fields) {
            const std::string where = Join(parent, field.name);
            // Which ids a list has is not known here.
            if (field.initial && !CheckValue(field, Json::Parse(*field.initial)->Root(), {}).empty()) {
                return Base::Err(Invalid("the initial value is not one the field takes", where));
            }
            if (auto good = CheckInitials(field.fields, where); !good) return good;
            for (const Case& one : field.cases) {
                if (auto good = CheckInitials(one.fields, where); !good) return good;
            }
        }
        return {};
    }

    // The field it leads to; none when it goes through what this editor does not know.
    Result<const Field*> ResolveWay(std::vector<Step>& way, const std::vector<Field>& siblings, const std::vector<Field>* const beside,
                                    const std::string& where) const {
        const std::vector<Field>* in = &siblings;
        for (std::size_t index = 0;; ++index) {
            Step& step = way[index];
            const Field* next = FindIn(*in, step.member);
            if (next == nullptr && index == 0 && beside != nullptr) next = FindIn(*beside, step.member);
            if (next == nullptr) return Base::Err(Invalid("goes through a field that is not there: " + step.member, where));
            if (index + 1 == way.size()) return next;
            if (next->type == FieldType::Raw) return nullptr;
            const RecordKind* record = next->type == FieldType::Reference ? result_.FindRecord(next->list) : nullptr;
            if (next->type == FieldType::Reference && leftOut_.contains(next->list)) return nullptr;
            if (record == nullptr && next->type != FieldType::Group) {
                return Base::Err(Invalid("goes through a field that leads nowhere: " + step.member, where));
            }
            if (record != nullptr) {
                step.list = next->list;
                step.byFile = next->byFile;
            }
            in = record == nullptr ? &next->fields : &record->fields;
        }
    }

    // The kind has no route when a member of it is what this editor does not know.
    Result<void> ResolveRoute(Kind& kind) const {
        const std::string where = Join(kind.kind, "route");
        bool isKnown = true;
        const auto find = [&](std::vector<Step> way, const std::string_view member, const bool isOwn, const auto& isIt) -> Result<std::vector<Step>> {
            const auto field = ResolveWay(way, kind.fields, nullptr, Join(where, member));
            if (!field) return Base::Err(field.error());
            if (*field == nullptr || (*field)->type == FieldType::Raw) {
                isKnown = false;
                return way;
            }
            const bool leaves = std::ranges::any_of(way, [](const Step& step) { return !step.list.empty(); });
            if ((isOwn && leaves) || !isIt(**field)) return Base::Err(Invalid("names no field a route can have there", Join(where, member)));
            return way;
        };
        RouteFields& route = *kind.route;
        const auto points = find(WayOf(route.points), "points", true, [&](const Field& field) {
            if (field.type != FieldType::List) return false;
            const Field& point = field.fields.front();
            if (point.type == FieldType::Raw) return true; // without a place, the kind has no route
            const auto at = std::ranges::find(point.fields, FieldType::Position, &Field::type);
            if (point.type != FieldType::Group || at == point.fields.end()) return false;
            route.at = at->name;
            if (field.max) route.most = static_cast<std::size_t>(*field.max);
            return true;
        });
        if (!points) return Base::Err(points.error());
        const auto loop = find(WayOf(route.loop), "loop", true, [&](const Field& field) {
            return field.type == FieldType::Choice && field.choices.size() > 1 && std::ranges::find(field.choices, route.loopValue, &Choice::value) != field.choices.end();
        });
        if (!loop) return Base::Err(loop.error());
        if (const auto on = find(WayOf(route.on), "on", true, [](const Field& field) { return field.type == FieldType::Boolean; }); !on) return Base::Err(on.error());
        auto radius = find(route.radius, "radius", false, [](const Field& field) { return field.type == FieldType::Number || field.type == FieldType::Integer; });
        if (!radius) return Base::Err(std::move(radius).error());
        route.radius = std::move(*radius);
        if (!isKnown || route.at.empty()) kind.route.reset();
        return {};
    }

    Result<void> Assets(const Json::ObjectView& root) {
        if (!root.Find("assets")) return NamedByLists({});
        const auto assets = detail::RequireObject(root, "assets", "");
        if (!assets) return Base::Err(assets.error());
        const auto kinds = detail::RequireArray(*assets, "kinds", "assets");
        if (!kinds) return Base::Err(kinds.error());
        std::set<std::string> names;
        std::set<std::string> leftOut;
        for (const Json::Value value : *kinds) {
            const auto object = value.AsObject();
            if (!object) return Base::Err(Invalid("not an object", "assets.kinds"));
            AssetKind kind;
            if (auto read = Text(*object, "name", "assets.kinds", kind.name); !read) return read;
            const std::string where = Join("assets", kind.name);
            if (!names.insert(kind.name).second) return Base::Err(Invalid("a kind is written twice", where));
            std::string holds;
            if (auto read = Text(*object, "holds", where, holds); !read) return read;
            if (holds == "model") kind.holds = AssetHolds::Model;
            else if (holds == "clips") kind.holds = AssetHolds::Clips;
            else if (holds == "sound") kind.holds = AssetHolds::Sound;
            else {
                leftOut.insert(kind.name);
                continue;
            }
            if (auto read = ReadAsset(*object, where, kind); !read) return read;
            result_.assets.push_back(std::move(kind));
        }
        for (AssetKind& kind : result_.assets) {
            for (const std::string& name : kind.moves) {
                if (!names.contains(name)) return Base::Err(Invalid("names no kind: " + name, Join(Join("assets", kind.name), "moves")));
            }
            std::erase_if(kind.moves, [&](const std::string& name) { return leftOut.contains(name); });
        }
        return NamedByLists(names);
    }

    // names: every kind of assets there is, those this editor does not know too.
    Result<void> NamedByLists(const std::set<std::string>& names) const {
        for (const ListSource& list : result_.lists) {
            for (const std::string& name : list.assetKinds) {
                const std::string where = Join(Join("lists", list.name), "asset_kind");
                if (!names.contains(name)) return Base::Err(Invalid("names no kind: " + name, where));
                const auto kind = std::ranges::find(result_.assets, name, &AssetKind::name);
                if (kind != result_.assets.end() && CatalogTypeOf(kind->holds) != list.catalogType) {
                    return Base::Err(Invalid("names a kind that is not of its catalog_type: " + name, where));
                }
            }
        }
        return {};
    }

    Result<void> Rules(const Json::ObjectView& object, const std::string& where, AssetKind& kind) {
        ModelRules& rules = kind.rules;
        for (const auto& [name, into] : {std::pair{"unscaled", &rules.isUnscaled}, std::pair{"bones", &rules.hasBones}, std::pair{"front", &rules.hasFront}}) {
            if (auto read = detail::Optional(object, name, where, *into); !read) return read;
        }
        if (auto read = detail::Optional(object, "ground_metres", where, rules.ground); !read) return read;
        if (!object.Find("nodes")) return {};
        const auto nodes = detail::RequireArray(object, "nodes", where);
        if (!nodes) return Base::Err(nodes.error());
        for (const Json::Value value : *nodes) {
            const std::string in = detail::JoinPlace(Join(where, "nodes"), rules.nodes.size());
            const auto node = value.AsObject();
            if (!node) return Base::Err(Invalid("not an object", in));
            ModelRules::Node one;
            if (auto read = Text(*node, "name", in, one.name); !read) return read;
            auto without = Label(*node, "without", in, true);
            if (!without) return Base::Err(std::move(without).error());
            one.without = std::move(*without);
            rules.nodes.push_back(std::move(one));
        }
        return {};
    }

    Result<void> ReadAsset(const Json::ObjectView& object, const std::string& where, AssetKind& kind) {
        auto label = Label(object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        kind.label = std::move(*label);
        auto help = Label(object, "help", where, false);
        if (!help) return Base::Err(std::move(help).error());
        kind.help = std::move(*help);
        auto owner = Label(object, "owner", where, false);
        if (!owner) return Base::Err(std::move(owner).error());
        kind.owner = std::move(*owner);
        const bool hasOwner = !kind.owner.Empty();
        if (auto read = Place(object, where, hasOwner, true, kind.place); !read) return read;
        if (auto read = detail::Optional(object, "new", where, kind.canAdd); !read) return read;
        if (auto read = detail::Optional(object, "private", where, kind.isPrivate); !read) return read;
        // Once in the public repository a clip stays in its history: the game may not forget to say it.
        if (kind.holds == AssetHolds::Clips && kind.canAdd && !kind.isPrivate) return Base::Err(Invalid("new clips have to be private", where));
        if (object.Find("pictures")) {
            const auto pictures = detail::RequireObject(object, "pictures", where);
            if (!pictures) return Base::Err(pictures.error());
            if (auto read = Place(*pictures, Join(where, "pictures"), hasOwner, true, kind.pictures.emplace()); !read) return read;
        }
        if (kind.holds != AssetHolds::Clips && (object.Find("moves") || object.Find("markers") || object.Find("sounds"))) {
            return Base::Err(Invalid("only clips move something, and sound", where));
        }
        for (const char* const rule : {"unscaled", "bones", "front", "ground_metres", "nodes"}) {
            if (kind.holds != AssetHolds::Model && object.Find(rule)) return Base::Err(Invalid("only a model has it", Join(where, rule)));
        }
        if (auto read = Rules(object, where, kind); !read) return read;
        if (object.Find("moves")) {
            if (auto read = Strings(object, "moves", where, kind.moves); !read) return read;
        }
        if (object.Find("markers")) {
            const std::string in = Join(where, "markers");
            const auto markers = detail::RequireObject(object, "markers", where);
            if (!markers) return Base::Err(markers.error());
            if (auto read = Place(*markers, in, hasOwner, false, kind.markers.emplace().place); !read) return read;
            if (auto read = Events(*markers, in, kind.markers->events); !read) return read;
        }
        if (!object.Find("sounds")) return {};
        const std::string in = Join(where, "sounds");
        const auto sounds = detail::RequireObject(object, "sounds", where);
        if (!sounds) return Base::Err(sounds.error());
        if (!kind.markers) return Base::Err(Invalid("sounds at no markers", in));
        AssetSounds& into = kind.sounds.emplace();
        if (auto read = Place(*sounds, in, hasOwner, false, into.place); !read) return read;
        if (auto read = Strings(*sounds, "groups", in, into.groups); !read) return read;
        if (auto read = Events(*sounds, in, into.events); !read) return read;
        const auto from = detail::RequireObject(*sounds, "from", in);
        if (!from) return Base::Err(from.error());
        const std::string file = Join(in, "from");
        for (const auto& [key, text] : {std::pair{"path", &into.from}, std::pair{"markers", &into.markersMember}, std::pair{"sounds", &into.soundsMember}}) {
            if (auto read = Text(*from, key, file, *text); !read) return read;
        }
        return Way(into.from, Join(file, "path"), hasOwner, false);
    }

    // A path with its places: a set's folder where the kind has sets, and a name where it has many files.
    static Result<void> Way(const std::string& path, const std::string& where, const bool hasOwner, const bool hasFile) {
        if (auto good = ContentPath(path, where); !good) return good;
        const std::size_t owner = path.find(kOwnerPlace);
        const bool isFolder = owner != std::string::npos && (owner == 0 || path[owner - 1] == '/') && path.substr(owner + kOwnerPlace.size()).starts_with('/');
        if (hasOwner ? !isFolder : owner != std::string::npos) return Base::Err(Invalid("{owner} is a folder of a kind with an owner, and only of one", where));
        const std::size_t file = path.find(kFilePlace);
        const bool isLast = file != std::string::npos && file + kFilePlace.size() == path.size() && (file == 0 || path[file - 1] == '/');
        if (hasFile ? !isLast : file != std::string::npos) return Base::Err(Invalid("{file} is the last of a path of many files, and only of one", where));
        return {};
    }

    static Result<void> Place(const Json::ObjectView& object, const std::string& where, const bool hasOwner, const bool hasFile, AssetPlace& place) {
        if (auto read = Text(object, "path", where, place.path); !read) return read;
        if (auto read = Text(object, "id", where, place.id); !read) return read;
        const bool isOne = place.id.find(kOwnerPlace) == std::string::npos && place.id.find(kNamePlace) == std::string::npos;
        if (isOne && (hasOwner || hasFile)) return Base::Err(Invalid("every one would be registered as the same", Join(where, "id")));
        if ((!hasOwner && place.id.find(kOwnerPlace) != std::string::npos) || (!hasFile && place.id.find(kNamePlace) != std::string::npos)) {
            return Base::Err(Invalid("{owner} is of a kind with an owner, and {name} of a path of many files", Join(where, "id")));
        }
        return Way(place.path, Join(where, "path"), hasOwner, hasFile);
    }

    static Result<void> Strings(const Json::ObjectView& object, const std::string_view key, const std::string& where, std::vector<std::string>& into) {
        const auto list = detail::RequireArray(object, key, where);
        if (!list) return Base::Err(list.error());
        for (const Json::Value value : *list) {
            const auto text = value.AsString();
            if (!text || text->empty()) return Base::Err(Invalid("not a name", Join(where, key)));
            into.emplace_back(*text);
        }
        return {};
    }

    Result<void> Events(const Json::ObjectView& object, const std::string& parent, std::vector<AssetEvent>& into) {
        const auto list = detail::RequireArray(object, "events", parent);
        if (!list) return Base::Err(list.error());
        for (const Json::Value value : *list) {
            const std::string where = detail::JoinPlace(Join(parent, "events"), into.size());
            const auto members = value.AsObject();
            if (!members) return Base::Err(Invalid("not an object", where));
            AssetEvent one;
            if (auto read = Text(*members, "event", where, one.event); !read) return read;
            if (std::ranges::find(into, one.event, &AssetEvent::event) != into.end()) return Base::Err(Invalid("a name is written twice", where));
            auto label = Label(*members, "label", where, true);
            if (!label) return Base::Err(std::move(label).error());
            one.label = std::move(*label);
            auto help = Label(*members, "help", where, false);
            if (!help) return Base::Err(std::move(help).error());
            one.help = std::move(*help);
            if (auto read = detail::Optional(*members, "once", where, one.once); !read) return read;
            if (members->Find("at")) {
                if (auto read = Text(*members, "at", where, one.at); !read) return read;
            }
            into.push_back(std::move(one));
        }
        return {};
    }

    static Result<void> ReadMore(const Json::ObjectView&, const std::string&, KindEvent&) { return {}; }
    static Result<void> ReadMore(const Json::ObjectView& object, const std::string& where, KindAction& action) {
        return detail::Optional(object, "used_only", where, action.usedOnly);
    }

    // A kind's events or actions, which need not be there.
    template <class One>
    Result<void> Named(const Json::ObjectView& object, const std::string_view key, const std::string& parent, std::vector<One>& into) {
        if (!object.Find(key)) return {};
        const auto list = detail::RequireArray(object, key, parent);
        if (!list) return Base::Err(list.error());
        for (const Json::Value value : *list) {
            const std::string where = detail::JoinPlace(Join(parent, key), into.size());
            const auto members = value.AsObject();
            if (!members) return Base::Err(Invalid("not an object", where));
            One one;
            if (auto read = Text(*members, "name", where, one.name); !read) return read;
            // '.' and [ ] are how a member inside another is said.
            if (one.name.find_first_of(".[]") != std::string::npos) return Base::Err(Invalid("not a name a scene can say", where));
            if (std::ranges::find(into, one.name, &One::name) != into.end()) return Base::Err(Invalid("a name is written twice", where));
            auto label = Label(*members, "label", where, true);
            if (!label) return Base::Err(std::move(label).error());
            one.label = std::move(*label);
            if (auto read = ReadMore(*members, where, one); !read) return read;
            into.push_back(std::move(one));
        }
        return {};
    }

    Result<void> ReadKind(const Json::Value& value) {
        Kind kind;
        const auto object = value.AsObject();
        if (!object) return Base::Err(Invalid("not an object", "placeable"));
        if (auto read = Text(*object, "kind", "placeable", kind.kind); !read) return read;
        const std::string where = kind.kind;
        if (result_.FindKind(kind.kind) != nullptr) return Base::Err(Invalid("a kind is written twice", where));
        auto label = Label(*object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        kind.label = std::move(*label);
        std::optional<std::string> icon;
        if (auto read = detail::Optional(*object, "icon", where, icon); !read) return read;
        kind.icon = icon.value_or("");
        const auto first = detail::RequireUint(*object, "first_id", where);
        if (!first) return Base::Err(first.error());
        if (*first < 1 || *first > kMaxObjectId) return Base::Err(Invalid("not an id an object can have", Join(where, "first_id")));
        kind.firstId = *first;
        if (auto read = detail::Optional(*object, "against_wall", where, kind.againstWall); !read) return read;
        auto fields = Fields(*object, where);
        if (!fields) return Base::Err(std::move(fields).error());
        kind.fields = std::move(*fields);
        if (auto read = ForOldEditors(kind.fields, where); !read) return read;
        if (auto read = Text(*object, "at", where, kind.at); !read) return read;
        if (auto read = Text(*object, "yaw", where, kind.yaw); !read) return read;
        if (auto read = Names(kind, kind.at, FieldType::Position, Join(where, "at")); !read) return read;
        if (auto read = Names(kind, kind.yaw, FieldType::Angle, Join(where, "yaw")); !read) return read;
        if (auto read = ReadBox(*object, kind); !read) return read;
        if (auto read = Named(*object, "events", where, kind.events); !read) return read;
        if (auto read = Named(*object, "actions", where, kind.actions); !read) return read;
        if (auto read = detail::Optional(*object, "state", where, kind.onOff); !read) return read;
        if (object->Find("starts")) {
            if (auto read = Text(*object, "starts", where, kind.starts); !read) return read;
            // One of its own, not of a group in it: it is shown in a place of its own.
            const auto field = std::ranges::find(kind.fields, kind.starts, &Field::name);
            if (field == kind.fields.end() || field->type != FieldType::Boolean) return Base::Err(Invalid("names no yes or no of the kind: " + kind.starts, Join(where, "starts")));
        }
        if (object->Find("route")) {
            const std::string in = Join(where, "route");
            const auto members = detail::RequireObject(*object, "route", where);
            if (!members) return Base::Err(members.error());
            RouteFields route;
            std::string radius;
            for (const auto& [key, into] : std::initializer_list<std::pair<const char*, std::string*>>{
                     {"points", &route.points}, {"loop", &route.loop}, {"loop_value", &route.loopValue}, {"on", &route.on}, {"radius", &radius}}) {
                if (auto read = Text(*members, key, in, *into); !read) return read;
            }
            route.radius = WayOf(radius);
            kind.route = std::move(route);
        }
        result_.kinds.push_back(std::move(kind));
        return {};
    }

    // An editor that does not know records reads a kind's fields too, those inside a type it knows.
    Result<void> ForOldEditors(const std::vector<Field>& fields, const std::string& parent) const {
        for (const Field& field : fields) {
            if (field.type == FieldType::Group) {
                if (auto read = ForOldEditors(field.fields, Join(parent, field.name)); !read) return read;
            }
            if (field.type != FieldType::Reference) continue;
            const bool isListed = std::ranges::find(result_.lists, field.list, &ListSource::name) != result_.lists.end();
            if (!isListed || field.byFile || !field.when.empty()) {
                return Base::Err(Invalid("an older editor cannot read this reference", Join(parent, field.name)));
            }
        }
        return {};
    }

    // That name is a field of the kind, of the type.
    static Result<void> Names(const Kind& kind, const std::string& name, const FieldType type, std::string where) {
        const Field* field = kind.FindField(name);
        if (field != nullptr && field->type == type) return {};
        return Base::Err(Invalid("names no field of the kind it needs: " + name, std::move(where)));
    }

    static Result<void> ReadBox(const Json::ObjectView& object, Kind& kind) {
        const std::string where = Join(kind.kind, "box");
        const auto box = detail::RequireObject(object, "box", kind.kind);
        if (!box) return Base::Err(box.error());
        const auto size = box->Find("size");
        const auto pivot = box->Find("pivot");
        const auto color = box->Find("color");
        const auto at = pivot ? detail::ThreeNumbers(*pivot) : std::nullopt;
        if (!size || !color || !at || !Between0And1(*at)) return Base::Err(Invalid("a box needs size, pivot and color", where));
        kind.box.pivot = *at;
        if (const auto name = size->AsString()) {
            kind.box.size = std::string(*name);
            if (auto read = Names(kind, std::string(*name), FieldType::Size, Join(where, "size")); !read) return read;
        } else if (const auto fixed = detail::ThreeNumbers(*size)) {
            if (std::ranges::min(*fixed) <= 0) return Base::Err(Invalid("not a size", Join(where, "size")));
            kind.box.size = *fixed;
        } else {
            const auto names = size->AsArray();
            if (!names || names->Size() != 3) return Base::Err(Invalid("not a size", Join(where, "size")));
            std::array<std::string, 3> sides;
            std::size_t index = 0;
            for (const Json::Value side : *names) {
                const auto field = side.AsString();
                if (!field) return Base::Err(Invalid("not a size", Join(where, "size")));
                sides[index] = *field;
                if (auto read = Names(kind, sides[index], FieldType::Number, Join(where, "size")); !read) return read;
                ++index;
            }
            kind.box.size = std::move(sides);
        }
        if (const auto name = color->AsString()) {
            kind.box.color = std::string(*name);
            return Names(kind, std::string(*name), FieldType::Color, Join(where, "color"));
        }
        const auto fixed = detail::ThreeNumbers(*color);
        if (!fixed || !Between0And1(*fixed)) return Base::Err(Invalid("not a color", Join(where, "color")));
        kind.box.color = *fixed;
        return {};
    }

    static bool Between0And1(const Three& three) { return std::ranges::min(three) >= 0 && std::ranges::max(three) <= 1; }

    Result<std::vector<Field>> Fields(const Json::ObjectView& object, const std::string& where) {
        const auto array = detail::RequireArray(object, "fields", where);
        if (!array) return Base::Err(array.error());
        std::vector<Field> fields;
        std::set<std::string> names;
        for (const Json::Value value : *array) {
            auto field = ReadField(value, where);
            if (!field) return Base::Err(std::move(field).error());
            if (!names.insert(field->name).second) {
                return Base::Err(Invalid("a field is written twice", Join(where, field->name)));
            }
            fields.push_back(std::move(*field));
        }
        for (Field& field : fields) {
            if (auto read = ResolveListen(field, fields, Join(where, field.name)); !read) return Base::Err(std::move(read).error());
        }
        return fields;
    }

    // Not heard when how loud it is, is said in a way this editor does not know.
    static Result<void> ResolveListen(Field& field, const std::vector<Field>& beside, const std::string& where) {
        if (!field.listen) return {};
        const Field* const volume = FindIn(beside, field.listen->volume);
        const Field* const group = FindIn(beside, field.listen->group);
        if (volume == nullptr || group == nullptr) return Base::Err(Invalid("names a field that is not beside it", Join(where, "listen")));
        if (volume->type == FieldType::Raw || group->type == FieldType::Raw) {
            field.listen.reset();
        } else if (volume->type != FieldType::Number || (group->type != FieldType::Choice && group->type != FieldType::Text)) {
            return Base::Err(Invalid("needs a number and a group's name", Join(where, "listen")));
        }
        return {};
    }

    Result<Field> ReadField(const Json::Value& value, const std::string& parent) {
        Field field;
        const auto object = value.AsObject();
        if (!object) return Base::Err(Invalid("not an object", Join(parent, "fields")));
        if (auto read = Text(*object, "name", Join(parent, "fields"), field.name); !read) return Base::Err(read.error());
        // '.' and [ ] are how a member inside another is said.
        if (field.name.find_first_of(".[]") != std::string::npos) return Base::Err(Invalid("not a name a field can have", Join(parent, field.name)));
        if (auto read = ReadType(*object, Join(parent, field.name), field); !read) return Base::Err(std::move(read).error());
        return field;
    }

    // Everything about a field but its name, which what a List is of does not have.
    Result<void> ReadType(const Json::ObjectView& written, const std::string& where, Field& field) {
        const Json::ObjectView* const object = &written;
        std::string type;
        if (auto read = Text(*object, "type", where, type); !read) return read;
        const auto* known = std::ranges::find(kTypes, std::string_view(type), &std::pair<std::string_view, FieldType>::first);
        field.type = known == std::end(kTypes) ? FieldType::Raw : known->second;
        auto label = Label(*object, "label", where, true);
        if (!label) return Base::Err(std::move(label).error());
        field.label = std::move(*label);
        auto help = Label(*object, "help", where, false);
        if (!help) return Base::Err(std::move(help).error());
        field.help = std::move(*help);
        std::optional<std::string> unit;
        std::optional<std::string> when;
        const auto rules = [&](const auto&... rule) {
            Result<void> read;
            (void)((read = detail::Optional(*object, rule.first, where, *rule.second)) && ...);
            return read;
        }(std::pair{"unit", &unit}, std::pair{"optional", &field.optional}, std::pair{"min", &field.min},
          std::pair{"max", &field.max}, std::pair{"above", &field.above}, std::pair{"nonzero", &field.nonzero},
          std::pair{"min_bytes", &field.minBytes}, std::pair{"max_bytes", &field.maxBytes}, std::pair{"decimals", &field.decimals},
          std::pair{"line_max_bytes", &field.lineMaxBytes}, std::pair{"when", &when});
        if (!rules) return Base::Err(rules.error());
        field.unit = unit.value_or("");
        // Of a type this editor does not know they may say something else.
        if (field.type != FieldType::Raw && field.min && field.max && *field.min > *field.max) return Base::Err(Invalid("at least more than at most", where));
        if (field.type == FieldType::Number || field.type == FieldType::Angle) {
            if (auto read = detail::Optional(*object, "step", where, field.step); !read) return read;
            if (field.step && !(std::isfinite(*field.step) && *field.step > 0)) return Base::Err(Invalid("not a step", Join(where, "step")));
            // To the seven decimals a description writes an angle with.
            const double turn = 2 * std::numbers::pi;
            const double steps = field.step ? std::round(turn / *field.step) : 0;
            if (field.step && field.type == FieldType::Angle && !(steps >= 1 && std::abs(turn / steps - *field.step) < 2e-7)) return Base::Err(Invalid("does not divide a turn", Join(where, "step")));
        }
        if (field.decimals > kMostDecimals) return Base::Err(Invalid("more decimals than a number has", Join(where, "decimals")));
        if (when) field.when = WayOf(*when);
        if (field.type == FieldType::Boolean) {
            if (auto read = detail::Optional(*object, "unwritten", where, field.unwritten); !read) return read;
            if (field.unwritten && !field.optional) return Base::Err(Invalid("says what it is unwritten and has to be written", Join(where, "unwritten")));
        }
        if (field.type == FieldType::Group) {
            auto fields = Fields(*object, where);
            if (!fields) return Base::Err(std::move(fields).error());
            field.fields = std::move(*fields);
        }
        if (field.type == FieldType::Reference) {
            const auto isKnown = Reference(*object, where, field);
            if (!isKnown) return Base::Err(isKnown.error());
            if (!*isKnown) {
                MakeRaw(field);
                return {};
            }
        }
        if (field.type == FieldType::Choice) {
            if (auto read = Choices(*object, where, field); !read) return read;
        }
        if (field.type == FieldType::List) {
            if (auto read = ListOf(*object, where, field); !read) return read;
        }
        if (field.type == FieldType::OneOf) {
            if (auto read = Cases(*object, where, field); !read) return read;
        }
        if (field.type == FieldType::Line) {
            if (auto read = Text(*object, "line", where, field.line); !read) return read;
        }
        if (const auto initial = object->Find("initial")) field.initial = detail::TextOf(*initial);
        return {};
    }

    // False for one to a kind, or written in a way, this editor does not know.
    Result<bool> Reference(const Json::ObjectView& object, const std::string& where, Field& field) const {
        if (auto read = Text(object, "list", where, field.list); !read) return Base::Err(std::move(read).error());
        std::optional<std::string> written;
        if (auto read = detail::Optional(object, "written", where, written); !read) return Base::Err(std::move(read).error());
        if (written && *written != "id" && *written != "file") return false;
        field.byFile = written == "file";
        const RecordKind* record = result_.FindRecord(field.list);
        const bool isList = std::ranges::find(result_.lists, field.list, &ListSource::name) != result_.lists.end();
        // A list of the same name still has the ids.
        if (leftOut_.contains(field.list) && (field.byFile || !isList)) return false;
        if (record != nullptr && record->IsOneFile()) return Base::Err(Invalid("refers to the one file of a kind: " + field.list, where));
        if (object.Find("listen")) {
            const auto listen = detail::RequireObject(object, "listen", where);
            if (!listen) return Base::Err(listen.error());
            field.listen.emplace();
            if (auto read = Text(*listen, "volume", Join(where, "listen"), field.listen->volume); !read) return Base::Err(std::move(read).error());
            if (auto read = Text(*listen, "group", Join(where, "listen"), field.listen->group); !read) return Base::Err(std::move(read).error());
        }
        if (record == nullptr && (!isList || field.byFile)) {
            return Base::Err(Invalid("refers to a list that is not there: " + field.list, where));
        }
        if (!field.byFile && !isList && record->id.empty()) {
            return Base::Err(Invalid("refers by id to what has none: " + field.list, where));
        }
        return true;
    }

    Result<void> ListOf(const Json::ObjectView& object, const std::string& where, Field& field) {
        const auto of = detail::RequireObject(object, "of", where);
        if (!of) return Base::Err(of.error());
        for (const auto& many : {field.min, field.max}) {
            if (many && (*many < 0 || *many != std::floor(*many))) return Base::Err(Invalid("not how many a list has", where));
        }
        Field one;
        if (auto read = ReadType(*of, Join(where, "of"), one); !read) return read;
        for (const auto& [key, into] : {std::pair{"unique", &field.unique}, std::pair{"chances", &field.chances}}) {
            if (!object.Find(key)) continue;
            if (auto read = Text(object, key, where, *into); !read) return read;
            // Nothing is said about what this editor does not know.
            const Field* named = FindIn(one.fields, *into);
            if (one.type == FieldType::Raw || (named != nullptr && named->type == FieldType::Raw)) into->clear();
        }
        if (!field.unique.empty()) {
            const Field* by = one.type == FieldType::Group ? FindIn(one.fields, field.unique) : nullptr;
            if (by == nullptr || (by->type != FieldType::Id && by->type != FieldType::Text) || !IsAlways(*by)) {
                return Base::Err(Invalid("not a text or an id every one has", Join(where, "unique")));
            }
        }
        if (!field.chances.empty()) {
            const Field* weight = FindIn(one.fields, field.chances);
            const bool isWeight = weight != nullptr && weight->type == FieldType::Integer && IsAlways(*weight) && weight->max &&
                                  weight->min >= 1.0;
            if (!isWeight) return Base::Err(Invalid("not a weight every one has, from 1 to a most", Join(where, "chances")));
        }
        field.fields.push_back(std::move(one));
        return {};
    }

    Result<void> Cases(const Json::ObjectView& object, const std::string& where, Field& field) {
        auto shared = Fields(object, where);
        if (!shared) return Base::Err(std::move(shared).error());
        field.fields = std::move(*shared);
        const auto cases = detail::RequireArray(object, "cases", where);
        if (!cases) return Base::Err(cases.error());
        for (const Json::Value value : *cases) {
            const auto written = value.AsObject();
            if (!written) return Base::Err(Invalid("not an object", Join(where, "cases")));
            Case one;
            if (auto read = Text(*written, "by", Join(where, "cases"), one.by); !read) return read;
            auto label = Label(*written, "label", Join(where, one.by), true);
            if (!label) return Base::Err(std::move(label).error());
            one.label = std::move(*label);
            auto fields = Fields(*written, where);
            if (!fields) return Base::Err(std::move(fields).error());
            one.fields = std::move(*fields);
            const Field* by = FindIn(one.fields, one.by);
            if (by == nullptr || (by->type != FieldType::Raw && !IsAlways(*by))) {
                return Base::Err(Invalid("not a field the case always has: " + one.by, where));
            }
            for (const Field& also : one.fields) {
                if (FindIn(field.fields, also.name) != nullptr) return Base::Err(Invalid("a field is written twice", Join(where, also.name)));
            }
            field.cases.push_back(std::move(one));
        }
        for (const Case& one : field.cases) {
            const auto has = std::ranges::count_if(field.cases, [&](const Case& other) { return FindIn(other.fields, one.by) != nullptr; });
            if (has != 1) return Base::Err(Invalid("two cases have the field one is known by: " + one.by, where));
        }
        if (field.cases.empty()) return Base::Err(Invalid("one of nothing", Join(where, "cases")));
        return {};
    }

    Result<void> Choices(const Json::ObjectView& object, const std::string& where, Field& field) {
        const auto choices = detail::RequireArray(object, "choices", where);
        if (!choices) return Base::Err(choices.error());
        for (const Json::Value value : *choices) {
            const auto one = value.AsObject();
            if (!one) return Base::Err(Invalid("not an object", Join(where, "choices")));
            Choice choice;
            if (auto read = Text(*one, "value", Join(where, "choices"), choice.value); !read) return read;
            auto label = Label(*one, "label", Join(where, choice.value), true);
            if (!label) return Base::Err(std::move(label).error());
            choice.label = std::move(*label);
            field.choices.push_back(std::move(choice));
        }
        if (field.choices.empty()) return Base::Err(Invalid("a choice of nothing", Join(where, "choices")));
        return {};
    }

    Description result_;
    // The records written in a way this editor does not know.
    std::set<std::string, std::less<>> leftOut_;
};

} // namespace

const Field* Kind::FindField(const std::string_view path) const noexcept {
    const std::vector<Field>* in = &fields;
    for (std::string_view rest = path;;) {
        const std::size_t dot = rest.find('.');
        const auto field = std::ranges::find(*in, rest.substr(0, dot), &Field::name);
        if (field == in->end()) return nullptr;
        if (field->type == FieldType::List && dot != std::string_view::npos) return nullptr; // which of them it does not say
        if (dot == std::string_view::npos) return &*field;
        in = &field->fields;
        rest.remove_prefix(dot + 1);
    }
}

const Kind* Description::FindKind(const std::string_view kind) const noexcept {
    const auto found = std::ranges::find(kinds, kind, &Kind::kind);
    return found == kinds.end() ? nullptr : &*found;
}

const RecordKind* Description::FindRecord(const std::string_view name) const noexcept {
    const auto found = std::ranges::find(records, name, &RecordKind::name);
    return found == records.end() ? nullptr : &*found;
}

std::optional<std::string> OwnerIn(std::string_view way, std::string_view path) {
    std::optional<std::string> owner;
    while (!way.empty()) {
        if (way.starts_with(kOwnerPlace)) {
            if (!owner) owner = path.substr(0, path.find('/')); // a whole folder where it is first
            if (owner->empty() || !path.starts_with(*owner)) return std::nullopt;
            path.remove_prefix(owner->size());
            way.remove_prefix(kOwnerPlace.size());
        } else if (way == kFilePlace) {
            if (path.empty() || path.find('/') != std::string_view::npos) return std::nullopt;
            return owner.value_or(std::string());
        } else {
            if (path.empty() || path.front() != way.front()) return std::nullopt;
            path.remove_prefix(1);
            way.remove_prefix(1);
        }
    }
    if (!path.empty()) return std::nullopt;
    return owner.value_or(std::string());
}

std::string_view CatalogTypeOf(const AssetHolds holds) noexcept { return holds == AssetHolds::Sound ? "sound" : "model"; }

AssetPlace PlaceOf(const AssetPlace& place, const std::string_view owner, const std::string_view file, const std::string_view name) {
    const auto with = [](std::string text, const std::string_view what, const std::string_view value) {
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + value.size())) text.replace(at, what.size(), value);
        return text;
    };
    return {with(with(place.path, kFilePlace, file), kOwnerPlace, owner), with(with(place.id, kNamePlace, name), kOwnerPlace, owner)};
}

std::optional<std::string> OwnerIn(const AssetPlace& place, const std::string_view path, const std::string_view id) {
    const auto owner = OwnerIn(place.path, path);
    if (!owner) return std::nullopt;
    const std::string way = PlaceOf(place, *owner, {}, kNamePlace).id;
    const std::size_t name = way.find(kNamePlace);
    if (name == std::string::npos) return way == id ? owner : std::nullopt;
    const std::string_view after = std::string_view(way).substr(name + kNamePlace.size());
    const bool fits = id.size() > name + after.size() && id.starts_with(std::string_view(way).substr(0, name)) && id.ends_with(after);
    return fits ? owner : std::nullopt;
}

std::optional<SoundingFiles> Description::SoundingWith(const std::string_view path) const {
    for (const AssetKind& kind : assets) {
        if (!kind.sounds) continue;
        for (const std::string& way : {kind.markers->place.path, kind.sounds->place.path, kind.sounds->from}) {
            const auto owner = OwnerIn(way, path);
            if (!owner) continue;
            return SoundingFiles{PlaceOf(kind.markers->place, *owner, {}, {}), PlaceOf(kind.sounds->place, *owner, {}, {}),
                                 PlaceOf({kind.sounds->from, {}}, *owner, {}, {}).path, &*kind.sounds};
        }
    }
    return std::nullopt;
}

bool Description::IsAssetFile(const std::string_view path) const {
    // Data can be beside the raw material, and is a record or nothing: it is not to be written unchecked.
    const bool isData = path.ends_with(".json");
    return SoundingWith(path) || std::ranges::any_of(assets, [&](const AssetKind& kind) {
        return (!isData && (OwnerIn(kind.place.path, path) || (kind.pictures && OwnerIn(kind.pictures->path, path)))) ||
               (kind.markers && OwnerIn(kind.markers->place.path, path));
    });
}

Result<Description> ParseDescription(const std::string_view text) {
    auto document = detail::ReadFormat(text, "gyo.game_description", "description");
    if (!document) return Base::Err(std::move(document).error());
    return Reader().Read(*document->Root().AsObject());
}

} // namespace editor
