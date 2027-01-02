#include "editor/level/Scene.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using detail::Invalid;

constexpr std::string_view kLastIds = "last_ids";

void Raise(Marks& marks, const std::string& kind, const std::uint64_t id) {
    std::uint64_t& mark = marks[kind];
    mark = std::max(mark, id);
}

Marks MarksOf(const Scene& scene) {
    Marks marks;
    for (const auto& object : scene.objects) Raise(marks, object->Kind(), object->Id());
    return marks;
}

std::uint64_t MarkOf(const Marks& marks, const std::string_view kind) {
    const auto found = marks.find(kind);
    return found == marks.end() ? 0 : found->second;
}

} // namespace

Result<std::shared_ptr<const SceneObject>> SceneObject::Read(std::string text, const std::string& where, const std::uint64_t most) {
    auto document = Json::Parse(text);
    const auto root = document ? document->Root().AsObject() : Json::JsonResult<Json::ObjectView>(Base::Err(document.error()));
    if (!root) return Base::Err(Invalid("an object of the scene is not a JSON object", where));
    const auto id = detail::RequireUint(*root, "id", where);
    if (!id) return Base::Err(id.error());
    if (*id < 1 || *id > most) return Base::Err(Invalid("not an id an object can have", detail::Join(where, "id")));
    auto kind = detail::RequireString(*root, "set", where);
    if (!kind) return Base::Err(std::move(kind).error());
    if (auto data = detail::RequireObject(*root, "data", where); !data) return Base::Err(std::move(data).error());
    std::shared_ptr<SceneObject> object(new SceneObject(std::move(text), std::move(*document)));
    object->id_ = *id;
    object->kind_ = std::move(*kind);
    return std::shared_ptr<const SceneObject>(std::move(object));
}

Json::ObjectView SceneObject::Data() const {
    return *document_.Root().AsObject()->Find("data")->AsObject();
}

std::shared_ptr<const SceneObject> Scene::Find(const std::uint64_t id) const noexcept {
    const auto found = std::ranges::find_if(objects, [&](const auto& object) { return object->Id() == id; });
    return found == objects.end() ? nullptr : *found;
}

bool operator==(const Scene& a, const Scene& b) {
    return std::ranges::equal(a.objects, b.objects,
                              [](const auto& one, const auto& other) { return one == other || one->Text() == other->Text(); });
}

std::vector<Difference> DifferencesOf(const Scene& mine, const Scene& theirs) {
    std::vector<Difference> all;
    for (const auto& one : mine.objects) {
        const auto other = theirs.Find(one->Id());
        if (!other) all.push_back({one, Difference::Is::OnlyMine});
        else if (one->Text() != other->Text()) all.push_back({one, Difference::Is::Other});
    }
    for (const auto& one : theirs.objects) {
        if (!mine.Find(one->Id())) all.push_back({one, Difference::Is::OnlyTheirs});
    }
    return all;
}

Result<SceneFile> SceneFile::Read(const std::string& text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON", Base::CauseDetail(document.error(), "scene")));
    const auto root = document->Root().AsObject();
    if (!root) return Base::Err(Invalid("not a JSON object", "scene"));
    const auto version = detail::RequireUint(*root, "version", "");
    if (!version) return Base::Err(version.error());
    if (*version != 1) return Base::Err(Invalid("a version this editor does not read", "version"));
    const auto objects = detail::RequireArray(*root, "objects", "");
    if (!objects) return Base::Err(objects.error());
    SceneFile file;
    file.text_ = text;
    std::set<std::uint64_t> ids;
    for (const Json::Value value : *objects) {
        const std::string where = "objects[" + std::to_string(file.objects_.objects.size()) + "]";
        auto object = SceneObject::Read(detail::TextOf(value), where);
        if (!object) return Base::Err(std::move(object).error());
        if (!ids.insert((*object)->Id()).second) return Base::Err(Invalid("an id is used twice", detail::Join(where, "id")));
        file.objects_.objects.push_back(std::move(*object));
    }
    file.used_ = MarksOf(file.objects_);
    if (root->Find(kLastIds)) {
        const auto last = detail::RequireObject(*root, kLastIds, "");
        if (!last) return Base::Err(last.error());
        for (const Json::Member member : *last) {
            const auto id = detail::RequireUint(*last, member.key, kLastIds);
            if (!id) return Base::Err(id.error());
            Raise(file.used_, std::string(member.key), *id);
        }
    }
    return file;
}

std::optional<std::uint64_t> SceneFile::NextId(const Description& description, const Scene& scene,
                                               const std::string_view kind) const {
    Marks used = used_;
    for (const auto& [other, id] : MarksOf(scene)) Raise(used, other, id);
    // Another kind that ran past its own ids may be here, or have been.
    const auto taken = [&](const std::uint64_t id) {
        return scene.Find(id) != nullptr || std::ranges::any_of(used, [&](const auto& mark) { return mark.second == id; });
    };
    const Kind* known = description.FindKind(kind);
    std::uint64_t id = std::max(MarkOf(used, kind) + 1, known == nullptr ? 1 : known->firstId);
    while (id <= kMaxObjectId && taken(id)) ++id;
    return id <= kMaxObjectId ? std::optional(id) : std::nullopt;
}

Result<std::string> SceneFile::Write(const Scene& scene) const {
    const auto document = Json::Parse(text_);
    GYO_ASSERT(document.has_value()); // read before
    const Json::ObjectView root = *document->Root().AsObject();
    // Those written before stay, so that a file is not changed where nothing was removed.
    Marks last;
    if (const auto written = root.Find(kLastIds)) {
        for (const Json::Member member : *written->AsObject()) last[std::string(member.key)] = *member.value.AsUint64();
    }
    const Marks before = last;
    const Marks there = MarksOf(scene);
    for (const auto& [kind, id] : used_) {
        if (id > MarkOf(there, kind)) last[kind] = id;
    }
    if (scene == objects_ && last == before) return text_;

    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 2});
    writer.BeginObject();
    const auto writeLast = [&] {
        writer.Key(kLastIds);
        writer.BeginObject();
        for (const auto& [kind, id] : last) {
            writer.Key(kind);
            writer.Uint(id);
        }
        writer.EndObject();
    };
    for (const Json::Member member : root) {
        if (member.key == kLastIds) {
            writeLast();
        } else if (member.key == "objects") {
            if (!last.empty() && !root.Find(kLastIds)) writeLast();
            writer.Key(member.key);
            writer.BeginArray();
            for (const auto& object : scene.objects) Json::WriteValue(writer, object->Root());
            writer.EndArray();
        } else {
            writer.Key(member.key);
            Json::WriteValue(writer, member.value);
        }
    }
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Invalid("the scene cannot be written", Base::CauseDetail(finished.error())));
    }
    return text += '\n';
}

void SceneFile::AddMarksOf(const SceneFile& game) {
    for (const auto& [kind, id] : game.used_) Raise(used_, kind, id);
}

void SceneFile::Saved(const Scene& scene, std::string text) {
    for (const auto& [kind, id] : MarksOf(scene)) Raise(used_, kind, id);
    objects_ = scene;
    text_ = std::move(text);
}

} // namespace editor::level
