#include "editor/assets/Credits.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"

#include <utility>

namespace editor::assets {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kSchema = "gyo.asset_credits";

} // namespace

Result<Credits> ParseCredits(const std::string_view text) {
    Credits credits;
    if (text.empty()) return credits;
    const auto document = detail::ReadFormat(text, kSchema, kCreditsPath);
    if (!document) return Base::Err(document.error());
    const auto listed = detail::RequireArray(*document->Root().AsObject(), "assets", kCreditsPath);
    if (!listed) return Base::Err(listed.error());
    for (const Json::Value value : *listed) {
        const auto one = value.AsObject();
        Credit credit = one ? Credit{detail::StringOr(*one, "made_by"), detail::StringOr(*one, "license"), detail::StringOr(*one, "from")} : Credit{};
        const std::string id = one ? detail::StringOr(*one, "id") : std::string();
        if (id.empty() || !credit.IsWhole()) return Base::Err(detail::Invalid("one without an id, or that does not say enough", std::string(kCreditsPath) + " " + id));
        if (!credits.emplace(id, std::move(credit)).second) return Base::Err(detail::Invalid("one is there twice", std::string(kCreditsPath) + " " + id));
    }
    return credits;
}

Result<std::string> WriteCredits(const Credits& credits) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kSchema);
    writer.Key("version");
    writer.Int(1);
    writer.Key("assets");
    writer.BeginArray();
    for (const auto& [id, credit] : credits) {
        writer.BeginObject();
        for (const auto& [key, value] : {std::pair("id", &id), std::pair("made_by", &credit.madeBy), std::pair("license", &credit.license), std::pair("from", &credit.from)}) {
            if (value->empty()) continue;
            writer.Key(key);
            writer.String(*value);
        }
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "cannot write who made the assets", Base::Describe(finished.error())));
    }
    return text += '\n';
}

} // namespace editor::assets
