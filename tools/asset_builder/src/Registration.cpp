#include "asset_builder/Registration.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Refused(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::InvalidRegistration, std::move(message), std::move(detail));
}

Error InvalidCatalog(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::InvalidCatalog, std::move(message), std::move(detail));
}

bool IsSpace(const char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// The closing quote of the string that opens at `at`.
std::size_t StringEnd(const std::string_view text, std::size_t at) {
    for (++at; at < text.size() && text[at] != '"'; ++at) {
        if (text[at] == '\\') ++at;
    }
    return at;
}

// Where the assets array and its elements are in a text that already read as a catalog, so only strings and nesting
// need tracking.
struct AssetsLayout final {
    std::size_t arrayOpen{};
    std::vector<std::pair<std::size_t, std::size_t>> elements; // [begin, end)
};

std::optional<AssetsLayout> FindAssets(const std::string_view text) {
    AssetsLayout layout;
    int depth = 0;
    bool inAssets = false;
    int assetsDepth = 0;
    std::size_t elementBegin = 0;
    for (std::size_t at = 0; at < text.size(); ++at) {
        const char c = text[at];
        if (c == '"') {
            const std::size_t begin = at;
            at = StringEnd(text, at);
            if (depth == 1 && !inAssets) {
                std::size_t next = at + 1;
                while (next < text.size() && IsSpace(text[next])) ++next;
                if (next < text.size() && text[next] == ':' && text.substr(begin, at + 1 - begin) == "\"assets\"") {
                    ++next;
                    while (next < text.size() && IsSpace(text[next])) ++next;
                    if (next >= text.size() || text[next] != '[') return std::nullopt;
                    layout.arrayOpen = next;
                    inAssets = true;
                    assetsDepth = depth + 1;
                    depth = assetsDepth;
                    at = next;
                }
            }
            continue;
        }
        if (c == '{' || c == '[') {
            if (inAssets && depth == assetsDepth) elementBegin = at;
            ++depth;
        } else if (c == '}' || c == ']') {
            --depth;
            if (inAssets && depth == assetsDepth) {
                layout.elements.emplace_back(elementBegin, at + 1);
            } else if (inAssets && depth == assetsDepth - 1) {
                return layout; // the assets array closed
            }
        }
    }
    return std::nullopt;
}

// The key a string token names, escapes decoded.
std::optional<std::string> KeyName(const std::string_view token) {
    auto document = Json::Parse(token);
    if (!document) return std::nullopt;
    auto name = document->Root().AsString();
    if (!name) return std::nullopt;
    return std::string(*name);
}

// The end of the value that starts at `at` in a text that already read as JSON: a string, an object or array with
// its nesting, or a literal or number up to what follows it.
std::size_t ValueEnd(const std::string_view text, std::size_t at) {
    if (text[at] == '"') return StringEnd(text, at) + 1;
    if (text[at] == '{' || text[at] == '[') {
        int depth = 0;
        for (; at < text.size(); ++at) {
            const char c = text[at];
            if (c == '"') {
                at = StringEnd(text, at);
            } else if (c == '{' || c == '[') {
                ++depth;
            } else if ((c == '}' || c == ']') && --depth == 0) {
                return at + 1;
            }
        }
        return at;
    }
    while (at < text.size() && text[at] != ',' && text[at] != '}' && text[at] != ']' && !IsSpace(text[at])) ++at;
    return at;
}

// The [begin, end) of the value of a member of the object at [objectBegin, objectEnd); a member of a nested object
// with the same name does not count.
std::optional<std::pair<std::size_t, std::size_t>> MemberValue(const std::string_view text, const std::size_t objectBegin,
                                                               const std::size_t objectEnd, const std::string_view key) {
    int depth = 0;
    for (std::size_t at = objectBegin; at < objectEnd; ++at) {
        const char c = text[at];
        if (c == '"') {
            const std::size_t begin = at;
            at = StringEnd(text, at);
            if (depth != 1) continue;
            std::size_t next = at + 1;
            while (next < objectEnd && IsSpace(text[next])) ++next;
            if (next >= objectEnd || text[next] != ':') continue; // a value, not a key
            const std::optional<std::string> name = KeyName(text.substr(begin, at + 1 - begin));
            ++next;
            while (next < objectEnd && IsSpace(text[next])) ++next;
            if (name == key && next < objectEnd) return std::pair{next, ValueEnd(text, next)};
            at = next - 1; // scan the value as usual
            continue;
        }
        if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return std::nullopt;
}

Result<std::string> Quoted(const std::string_view value) {
    std::string out;
    Json::Writer writer(out);
    writer.String(value);
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Refused("cannot be written as a JSON string", Base::CauseDetail(done.error(), value)));
    }
    return out;
}

std::size_t LineStart(const std::string_view text, std::size_t at) {
    while (at > 0 && text[at - 1] != '\n') --at;
    return at;
}

// The whitespace that starts the line holding at.
std::string LeadingSpace(const std::string_view text, const std::size_t at) {
    std::size_t end = LineStart(text, at);
    const std::size_t begin = end;
    while (end < text.size() && (text[end] == ' ' || text[end] == '\t')) ++end;
    return std::string(text.substr(begin, end - begin));
}

// One indentation level: a tab when the text indents with tabs, otherwise two spaces.
std::string IndentUnit(const std::string_view indentation) {
    return indentation.find('\t') != std::string_view::npos ? "\t" : "  ";
}

// The whitespace before begin on its line, or the line's own indentation and one more level when something else
// precedes it.
std::string Indentation(const std::string_view text, const std::size_t begin) {
    const std::size_t lineStart = LineStart(text, begin);
    for (const char c : text.substr(lineStart, begin - lineStart)) {
        if (c != ' ' && c != '\t') {
            const std::string outer = LeadingSpace(text, begin);
            return outer + IndentUnit(outer);
        }
    }
    return std::string(text.substr(lineStart, begin - lineStart));
}

// The line ending the text uses: CRLF when its first line ends so.
std::string_view LineEnding(const std::string_view text) {
    const std::size_t end = text.find('\n');
    return end != std::string_view::npos && end > 0 && text[end - 1] == '\r' ? "\r\n" : "\n";
}

// The entry of a catalog with that id.
std::optional<std::size_t> EntryOf(const Asset::Catalog& catalog, const std::string_view id) {
    for (std::size_t index = 0; index < catalog.assets.size(); ++index) {
        if (catalog.assets[index].id.Text() == id) return index;
    }
    return std::nullopt;
}

bool IsAssetPath(const std::string_view path) noexcept {
    return Asset::IsRelativeContentPath(path) && path != Asset::kContentManifestName;
}

} // namespace

Result<RegistrationPlan> PlanRegistration(const Asset::Content& content, const RegistrationRequest& request) {
    if (!Asset::IsValidAssetId(request.id)) {
        return Base::Err(Refused("an asset id is ASCII [a-z0-9._-], 1 to " + std::to_string(Asset::kMaxAssetIdLength) +
                                     " characters",
                                 request.id));
    }
    if (request.type.empty()) return Base::Err(Refused("the asset type is empty", request.id));
    if (!IsAssetPath(request.path)) return Base::Err(Refused("not a relative content path", request.path));
    if (request.settings) {
        auto compact = CompactSettings(*request.settings);
        if (!compact) return Base::Err(std::move(compact).error());
        if (*compact != *request.settings) return Base::Err(Refused("the settings are not compact JSON", *request.settings));
    }
    const std::vector<std::string>& names = content.manifest.catalogs;
    if (names.empty()) return Base::Err(Refused("content.json lists no catalog"));

    std::optional<std::size_t> named;
    if (request.catalog) {
        for (std::size_t index = 0; index < names.size(); ++index) {
            if (names[index] == *request.catalog) named = index;
        }
        if (!named) return Base::Err(Refused("content.json lists no such catalog", *request.catalog));
    }

    RegistrationPlan plan{named.value_or(0), false, std::nullopt};
    for (std::size_t catalog = 0; catalog < content.catalogs.size(); ++catalog) {
        const std::vector<Asset::CatalogEntry>& entries = content.catalogs[catalog].assets;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const Asset::CatalogEntry& existing = entries[index];
            if (existing.id.Text() == request.id) {
                if (existing.type != request.type) {
                    return Base::Err(Refused("the id is registered with another type",
                                             request.id + " is " + existing.type + " in " + names[catalog]));
                }
                if (named && *named != catalog) {
                    return Base::Err(Refused("the id is registered in another catalog",
                                             request.id + " is in " + names[catalog]));
                }
                plan.catalog = catalog;
                plan.update = true;
                if (existing.path != request.path) plan.previousPath = existing.path;
            } else if (existing.path == request.path) {
                return Base::Err(Refused("the path is registered under another id",
                                         request.path + " is " + existing.id.Text() + " in " + names[catalog]));
            }
        }
    }
    return plan;
}

Result<std::string> CompactSettings(const std::string_view json) {
    auto document = Json::Parse(json);
    if (!document || document->Root().GetKind() != Json::Kind::Object) {
        return Base::Err(Refused("the settings are not a JSON object", std::string(json)));
    }
    std::string out;
    Json::Writer writer(out);
    Json::WriteValue(writer, document->Root());
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Refused("the settings cannot be written as JSON", Base::CauseDetail(done.error(), json)));
    }
    return out;
}

Asset::Catalog PlannedCatalog(const Asset::Catalog& catalog, const std::span<const RegistrationRequest> requests) {
    Asset::Catalog planned = catalog;
    for (const RegistrationRequest& request : requests) {
        if (const std::optional<std::size_t> entry = EntryOf(planned, request.id)) {
            planned.assets[*entry].path = request.path;
            if (request.settings) planned.assets[*entry].settings = request.settings;
        } else {
            planned.assets.push_back(
                Asset::CatalogEntry{Asset::AssetId(request.id), request.type, request.path, {}, request.settings, {}});
        }
    }
    return planned;
}

Asset::Catalog PlannedCatalog(const Asset::Catalog& catalog, const RegistrationRequest& request) {
    return PlannedCatalog(catalog, std::span(&request, 1));
}

namespace {

// The text after one request. The text reads as a catalog; the whole edit is compared as data afterwards.
Result<std::string> EditOne(const std::string_view text, const RegistrationRequest& request) {
    auto catalog = Asset::ParseCatalog(text);
    if (!catalog) return Base::Err(InvalidCatalog("not a catalog", Base::Describe(catalog.error())));
    const std::optional<std::size_t> entry = EntryOf(*catalog, request.id);
    const bool samePath = entry && catalog->assets[*entry].path == request.path;
    const bool sameSettings = !request.settings || (entry && catalog->assets[*entry].settings == request.settings);
    if (samePath && sameSettings) return std::string(text);
    const std::optional<AssetsLayout> layout = FindAssets(text);
    if (!layout || layout->elements.size() != catalog->assets.size()) {
        return Base::Err(InvalidCatalog("the assets array could not be located in the text"));
    }
    auto path = Quoted(request.path);
    if (!path) return Base::Err(std::move(path).error());

    std::string edited(text);
    if (entry) {
        const std::size_t begin = layout->elements[*entry].first;
        std::size_t end = layout->elements[*entry].second;
        if (!sameSettings) {
            const std::size_t before = edited.size();
            if (const auto value = MemberValue(edited, begin, end, "settings")) {
                edited.replace(value->first, value->second - value->first, *request.settings);
            } else {
                std::size_t last = end - 1; // the entry's closing brace
                while (last > begin && IsSpace(edited[last - 1])) --last;
                edited.insert(last, ", \"settings\": " + *request.settings);
            }
            end = end + edited.size() - before; // the entry's end moved with its settings
        }
        if (!samePath) {
            const auto value = MemberValue(edited, begin, end, "path");
            if (!value) return Base::Err(InvalidCatalog("the entry's path could not be located in the text", request.id));
            edited.replace(value->first, value->second - value->first, *path);
        }
    } else {
        auto id = Quoted(request.id);
        if (!id) return Base::Err(std::move(id).error());
        auto type = Quoted(request.type);
        if (!type) return Base::Err(std::move(type).error());
        // The form content.json's catalogs are written in (assets/<product>/asset_catalog.json).
        std::string line = "{\"id\": " + *id + ", \"type\": " + *type + ", \"path\": " + *path;
        if (request.settings) line += ", \"settings\": " + *request.settings;
        line += "}";
        const std::string_view newline = LineEnding(text);
        if (layout->elements.empty()) {
            std::size_t close = layout->arrayOpen + 1;
            while (close < edited.size() && IsSpace(edited[close])) ++close;
            const std::string outer = LeadingSpace(edited, layout->arrayOpen);
            edited.replace(layout->arrayOpen + 1, close - layout->arrayOpen - 1,
                           std::string(newline) + outer + IndentUnit(outer) + line + std::string(newline) + outer);
        } else {
            const auto [begin, end] = layout->elements.back();
            edited.insert(end, "," + std::string(newline) + Indentation(edited, begin) + line);
        }
    }

    return edited;
}

} // namespace

Result<std::string> EditCatalogText(const std::string_view text, const std::span<const RegistrationRequest> requests) {
    auto catalog = Asset::ParseCatalog(text);
    if (!catalog) return Base::Err(InvalidCatalog("not a catalog", Base::Describe(catalog.error())));
    std::string edited(text);
    for (const RegistrationRequest& request : requests) {
        auto next = EditOne(edited, request);
        if (!next) return Base::Err(std::move(next).error());
        edited = std::move(next).value();
    }
    // The edit must change exactly those entries: compare the result as data.
    auto reread = Asset::ParseCatalog(edited);
    if (!reread || *reread != PlannedCatalog(*catalog, requests)) {
        return Base::Err(InvalidCatalog("editing the catalog text changed more than the entries",
                                        requests.empty() ? std::string() : requests.front().id));
    }
    return edited;
}

Result<std::string> EditCatalogText(const std::string_view text, const RegistrationRequest& request) {
    return EditCatalogText(text, std::span(&request, 1));
}

} // namespace asset_builder
