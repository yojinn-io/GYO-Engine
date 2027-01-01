#include "world/ContentReading.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "world/AssetKinds.hpp"
#include "world/ContentText.hpp"
#include "world/Records.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/base/Assert.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

// With its '/', so one folder's name does not begin another's.
std::string FolderOf(const std::string& path) { return path.substr(0, path.rfind('/') + 1); }

// The index whose list a file of this path would be on; empty: none's.
std::string IndexFor(const std::string& path) {
    for (const data::RecordNote& kind : ContentRecords()) {
        if (std::holds_alternative<data::OneFile>(kind.files.source)) continue; // read whatever the others are: never asked about here
        if (path.starts_with(FolderOf(IndexOf(kind.files)))) return IndexOf(kind.files);
    }
    return {};
}

} // namespace

const std::string& IndexOf(const data::ContentList& list) { return std::get<data::ListedFiles>(list.source).index; }

void ReadClientSettings(ContentReading& reading) {
    const auto read = [&](const data::RecordNote& kind, const auto& parse) {
        const std::string& path = std::get<data::OneFile>(kind.files.source).file;
        data::Refusal refusal;
        const auto text = reading.Text(path, refusal.detail);
        if (text && parse(*text, refusal)) {
            reading.Read(path);
        } else {
            reading.Refuse(path, std::move(refusal));
        }
    };
    // (The Client starts without the sounds' file, silent. Here it is wrong: nothing in the editor makes it again.)
    read(present::SoundRecord(), [](const std::string& text, data::Refusal& refusal) { return present::ParseSoundSettings(text, refusal).has_value(); });
    read(present::ControlsRecord(), [](const std::string& text, data::Refusal& refusal) { return present::ParseControlsSettings(text, refusal).has_value(); });
}

std::optional<std::vector<std::string>> ParseFolders(const std::string_view text, const std::string& member, const std::string& noun, std::string& error) {
    data::Refusal refusal;
    auto list = data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const std::string what = "the " + noun + " list";
        const auto json = data::AsObject(document.Root(), what);
        data::OnlyMembers(json, {"version", member}, what);
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto files = data::Member(json, member).AsArray();
        if (!files) throw std::runtime_error(member + " is not an array");
        std::vector<std::string> names;
        for (const auto file : *files) names.push_back(data::ContentPath(file, "a " + noun + " file"));
        if (names.empty()) throw std::runtime_error("the list names no " + noun);
        return names;
    });
    error = std::move(refusal.detail);
    return list;
}

std::optional<std::string> IdOf(const std::string_view text) {
    data::Refusal ignored;
    return data::ReadOrRefuse(ignored, [&] {
        const auto document = data::ParseDocument(text);
        return data::ReadIdField(sim::kMaxContentIdBytes, data::Member(data::AsObject(document.Root(), "the file"), "id"), "id");
    });
}

void RefuseName(const std::span<const UnreadRecord> unread, const std::string_view id, const std::string& missing) {
    const auto unreadOf = [&](const std::optional<std::string>& its) { return std::ranges::find(unread, its, &UnreadRecord::id); };
    auto its = unreadOf(std::string(id));
    if (its == unread.end()) its = unreadOf(std::nullopt);
    if (its != unread.end()) throw data::NotRead(its->because);
    throw std::runtime_error(missing);
}

sim::LineTexts LinesOf(const GameContent& game) {
    sim::LineTexts lines;
    for (const character::CharacterDefinition& kind : game.characters.kinds) (void)character::AddLines(lines, kind);
    for (const sim::EffectDefinition& effect : game.effects) (void)lines.Add(effect.name.line, effect.name.text, "name");
    for (const sim::ItemDefinition& item : game.items) (void)lines.Add(item);
    return lines;
}

std::optional<std::string> ContentReading::Text(const std::string& path, std::string& why) {
    const auto given = std::ranges::find(replaced_, path, &ReplacedFile::path);
    if (given != replaced_.end()) return given->text;
    const std::string file = root_ + "/" + path;
    auto text = ReadContentText(files_, file, why);
    if (!text) why.erase(0, file.size() + 2);
    return text;
}

std::optional<std::vector<ContentReading::File>> ContentReading::List(const data::ContentList& list, const ParseList parse) {
    const auto& [index, member] = std::get<data::ListedFiles>(list.source);
    auto& listed = lists_[index];
    std::string why;
    const auto text = Text(index, why);
    const auto names = text ? parse(*text, why) : std::nullopt;
    if (!names) {
        Refuse(index, {.detail = why});
        return std::nullopt;
    }
    listed.emplace();
    std::vector<File> files;
    for (const std::string& name : *names) {
        File& file = files.emplace_back(File{.name = name, .path = FolderOf(index) + name, .text = {}});
        file.text = Text(file.path, why);
        listed->insert(file.path);
        if (file.text) continue;
        Refuse(index, {.member = member + "[" + std::to_string(files.size() - 1) + "]",
                       .message = data::Words{"このファイルがありません", "There is no such file"},
                       .detail = file.path + ": " + why});
    }
    Read(index);
    return files;
}

void ContentReading::Read(const std::string& path) {
    const bool given = std::ranges::find(replaced_, path, &ReplacedFile::path) != replaced_.end();
    if (given && std::ranges::find(read_.checked, path) == read_.checked.end()) read_.checked.push_back(path);
}

void ContentReading::ReadGiven(const std::string& by) {
    std::string because;
    if (const auto waiting = std::ranges::find(read_.unread, by, &ContentUnread::path); waiting != read_.unread.end()) because = waiting->because;
    if (!by.empty() && std::ranges::find(read_.problems, by, &ContentProblem::path) != read_.problems.end()) because = by;
    for (const std::string& path : given_.Taken()) {
        if (!accounted_.insert(path).second) continue;
        if (because.empty()) {
            Read(path);
        } else {
            read_.unread.push_back({.path = path, .object = {}, .because = because});
        }
    }
}

void ContentReading::EndGiven(const CheckedWith with) { ended_.insert(with); }

void ContentReading::Refuse(const std::string& path, data::Refusal refusal) {
    if (refusal.because) {
        // A list may name a file twice.
        if (std::ranges::find(read_.unread, path, &ContentUnread::path) != read_.unread.end()) return;
        read_.unread.push_back({.path = path, .object = refusal.object, .because = std::move(*refusal.because)});
        return;
    }
    Read(path);
    if (std::ranges::find(read_.problems, path, &ContentProblem::path) != read_.problems.end()) return;
    std::string said = root_ + "/" + path + ": " + refusal.detail;
    read_.problems.push_back({.path = path, .what = std::move(refusal), .error = std::move(said)});
}

bool ContentReading::Stop() {
    stoppedAt_ = read_.problems.back().path;
    return false;
}

bool ContentReading::Stop(const std::string& error) {
    // It begins with the file's path, or names none.
    ContentProblem problem{.path = {}, .what = {.detail = error}, .error = error};
    const std::string under = root_ + "/";
    const std::size_t end = error.starts_with(under) ? error.find(": ", under.size()) : std::string::npos;
    if (end != std::string::npos) {
        problem.path = error.substr(under.size(), end - under.size());
        problem.what.detail = error.substr(end + 2);
    }
    read_.problems.push_back(std::move(problem));
    return Stop();
}

std::map<std::string, std::string> ContentReading::Registered() {
    namespace AS = GYO::Engine::Asset;
    std::map<std::string, std::string> types;
    std::string why;
    const auto text = Text("asset_catalog.json", why);
    if (!text) return types;
    const auto catalog = AS::ParseCatalog(*text);
    if (!catalog) return types;
    for (const AS::CatalogEntry& entry : catalog->assets) types.emplace(entry.path, entry.type);
    return types;
}

void ContentReading::Finish(const std::optional<std::set<std::string>>& scenes) {
    const std::map<std::string, std::string> registered = replaced_.empty() ? std::map<std::string, std::string>{} : Registered();
    for (const ReplacedFile& file : replaced_) {
        const std::string& path = file.path;
        if (std::ranges::find(read_.checked, path) != read_.checked.end()) continue;
        if (std::ranges::find(read_.unread, path, &ContentUnread::path) != read_.unread.end()) continue;
        // What stopped the reading names it, or came before it.
        const std::optional<CheckedWith> with = CheckedWithOf(path);
        if ((with || given_.Taken().contains(path)) && !ended_.contains(with.value_or(CheckedWith::Characters))) {
            GYO_ASSERT(!stoppedAt_.empty() && "the models are read unless something stops the reading");
            read_.unread.push_back({.path = path, .object = {}, .because = stoppedAt_});
            continue;
        }
        // Nothing reads one here, also when nothing stops the reading: this has nothing to say of it. One of a weapon's is
        // in the weapons' folder all the same, so it is not left to wait for a weapon that is wrong.
        if (IsAssetFile(path)) {
            read_.unlisted.push_back(path);
            continue;
        }
        const std::string index = IndexFor(path);
        const auto list = lists_.find(index);
        // The files of its kind; nullopt: what lists them was not read, because of this file.
        std::optional<std::set<std::string>> listed = index.empty() ? scenes : std::nullopt;
        std::string because = stoppedAt_;
        if (list != lists_.end()) {
            listed = list->second;
            if (!listed) because = index;
        }
        const bool ofAKind = path.ends_with(".json") && (!index.empty() || !scenes || std::ranges::any_of(*scenes, [&](const std::string& scene) {
            return FolderOf(scene) == FolderOf(path);
        }));
        const auto type = registered.find(path);
        if (!ofAKind && type != registered.end() && !ended_.contains(CheckedWith::Characters)) {
            // By its id it may be a monster's: who has it was not read.
            read_.unread.push_back({.path = path, .object = {}, .because = stoppedAt_});
        } else if (!ofAKind && type != registered.end() && type->second == "model") {
            read_.unlisted.push_back(path);
        } else if (!ofAKind) {
            read_.unknown.push_back(path);
        } else if (listed && !listed->contains(path)) {
            read_.unlisted.push_back(path);
        } else {
            GYO_ASSERT(!because.empty() && "what stops the reading before the scenes names its file");
            read_.unread.push_back({.path = path, .object = {}, .because = std::move(because)});
        }
    }
}

} // namespace object_fps_pvp::world
