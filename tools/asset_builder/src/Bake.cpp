#include "asset_builder/Bake.hpp"

#include "FileAccess.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/os/Process.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <span>
#include <string_view>
#include <utility>

namespace asset_builder {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Process = GYO::Engine::OS::Process;

constexpr std::int64_t kBakeVersion = 1;
constexpr std::int64_t kReportVersion = 1;

Error Fail(const ErrorCode code, std::string message, std::string detail) {
    return Error::Make(code, std::move(message), std::move(detail));
}

std::string TextOf(const std::vector<std::byte>& bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// The document's root object; none when the text is not JSON or its root is not an object.
std::optional<Json::Document> ObjectDocument(const std::vector<std::byte>& bytes) {
    auto document = Json::Parse(TextOf(bytes));
    if (!document || !document->Root().AsObject()) return std::nullopt;
    return std::move(*document);
}

std::optional<Json::ObjectView> ObjectMember(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return std::nullopt;
    const auto member = value->AsObject();
    if (!member) return std::nullopt;
    return *member;
}

std::optional<std::string> StringMember(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return std::nullopt;
    const auto text = value->AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

// The strings of an array member; none when it is missing, not an array or holds anything else.
std::optional<std::vector<std::string>> StringsMember(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return std::nullopt;
    const auto array = value->AsArray();
    if (!array) return std::nullopt;
    std::vector<std::string> strings;
    for (const Json::Value element : *array) {
        const auto text = element.AsString();
        if (!text) return std::nullopt;
        strings.emplace_back(*text);
    }
    return strings;
}

std::optional<std::int64_t> VersionOf(const Json::ObjectView& object) {
    const auto value = object.Find("version");
    if (!value) return std::nullopt;
    const auto version = value->AsInt64();
    if (!version) return std::nullopt;
    return *version;
}

// What bake.json names: the command that brings the content up to date and the report its assembly writes.
struct BakeFile final {
    std::vector<std::string> command;
    std::string report;
};

std::optional<BakeResult> ResultOf(const std::string_view word) {
    for (const BakeResult result : {BakeResult::Processed, BakeResult::Cached, BakeResult::Kept, BakeResult::Copied}) {
        if (word == ToString(result)) return result;
    }
    return std::nullopt;
}

Result<BakeFile> ReadBakeFile(const std::string& path) {
    auto present = detail::Exists(path);
    if (!present) return Base::Err(std::move(present).error());
    if (!*present) {
        return Base::Err(Fail(ErrorCode::NotConfigured, "the build directory has no content of that product",
                              "no bake.json at " + path));
    }
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const auto document = ObjectDocument(*bytes);
    std::optional<std::vector<std::string>> command;
    std::optional<std::string> report;
    if (document) {
        const Json::ObjectView object = *document->Root().AsObject();
        if (VersionOf(object) == kBakeVersion) {
            command = StringsMember(object, "command");
            report = StringMember(object, "report");
        }
    }
    if (!command || command->empty() || !report || report->empty()) {
        return Base::Err(Fail(ErrorCode::NotConfigured, "the build directory's bake.json is not one this version reads",
                              path + " is not version 1 with a command of strings and a report path"));
    }
    return BakeFile{std::move(*command), std::move(*report)};
}

std::string ExitText(const Process::RunExit& ended) {
    if (ended.code) return "exit status " + std::to_string(*ended.code);
    if (ended.signal) return "signal " + std::to_string(*ended.signal);
    return "an unknown end";
}

std::string WithOutput(std::string detail, const std::string& output) {
    if (!output.empty()) detail += "\n" + output;
    return detail;
}

std::optional<BakeEntry> EntryOf(const Json::Value& value) {
    const auto object = value.AsObject();
    if (!object) return std::nullopt;
    BakeEntry entry;
    auto path = StringMember(*object, "path");
    auto ids = StringsMember(*object, "ids");
    const auto word = StringMember(*object, "result");
    const auto result = word ? ResultOf(*word) : std::nullopt;
    if (!path || !ids || !result) return std::nullopt;
    entry.path = std::move(*path);
    entry.ids = std::move(*ids);
    entry.result = *result;
    entry.processor = StringMember(*object, "processor");
    if (const auto cached = object->Find("cached")) {
        if (const auto flag = cached->AsBool()) entry.cached = *flag;
    }
    return entry;
}

// The failure the report names: which file, its ids and processor, the problem, and the processor's output.
std::string FailureText(const Json::ObjectView& failure) {
    const auto problem = StringMember(failure, "problem").value_or("failed");
    const auto path = StringMember(failure, "path");
    if (!path) return problem;
    std::string text = *path;
    if (const auto ids = StringsMember(failure, "ids"); ids && !ids->empty()) {
        text += " (";
        for (std::size_t i = 0; i < ids->size(); ++i) text += (i == 0 ? "" : ", ") + (*ids)[i];
        text += ")";
    }
    if (const auto processor = StringMember(failure, "processor")) text += " with " + *processor;
    text += ": " + problem;
    if (const auto log = StringMember(failure, "log"); log && !log->empty()) text += "\n" + *log;
    return text;
}

// What report.json says; BakeFailed when it says the assembly failed or is not a report this version reads.
Result<std::vector<BakeEntry>> ReadReport(const std::string& path, const std::string& output) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const auto document = ObjectDocument(*bytes);
    const auto unread = [&] {
        return Base::Err(Fail(ErrorCode::BakeFailed, "the assembly's report is not one this version reads",
                              WithOutput(path, output)));
    };
    if (!document) return unread();
    const Json::ObjectView object = *document->Root().AsObject();
    std::optional<bool> flag;
    if (const auto succeeded = object.Find("succeeded"); succeeded && succeeded->AsBool()) flag = *succeeded->AsBool();
    if (VersionOf(object) != kReportVersion || !flag) return unread();
    if (!*flag) {
        const auto failure = ObjectMember(object, "failure");
        return Base::Err(Fail(ErrorCode::BakeFailed, "the assembly failed",
                              failure ? FailureText(*failure) : WithOutput("no failure named", output)));
    }
    const auto entries = object.Find("entries");
    if (!entries || !entries->AsArray()) return unread();
    std::vector<BakeEntry> read;
    for (const Json::Value value : *entries->AsArray()) {
        auto entry = EntryOf(value);
        if (!entry) return unread();
        read.push_back(std::move(*entry));
    }
    return read;
}

// The product asked for, or the one product whose content the build directory has.
Result<std::string> ProductOf(const BakeRequest& request) {
    if (request.product) return *request.product;
    const std::string content = request.buildDirectory + "/content";
    auto present = detail::Exists(content);
    if (!present) return Base::Err(std::move(present).error());
    std::vector<std::string> products;
    if (*present) {
        auto names = detail::ListDirectory(content);
        if (!names) return Base::Err(std::move(names).error());
        for (const std::string& name : *names) {
            auto configured = detail::Exists(content + "/" + name + "/bake.json");
            if (!configured) return Base::Err(std::move(configured).error());
            if (*configured) products.push_back(name);
        }
    }
    if (products.size() == 1) return products.front();
    if (products.empty()) {
        return Base::Err(Fail(ErrorCode::NotConfigured, "the build directory has no product's content",
                              "no bake.json under " + content));
    }
    std::string listed;
    for (const std::string& product : products) listed += (listed.empty() ? "" : ", ") + product;
    return Base::Err(Fail(ErrorCode::NotConfigured, "the build directory has more than one product; name one",
                          "products: " + listed));
}

} // namespace

const char* ToString(const BakeResult result) noexcept {
    switch (result) {
    case BakeResult::Processed: return "processed";
    case BakeResult::Cached: return "cached";
    case BakeResult::Kept: return "kept";
    case BakeResult::Copied: return "copied";
    }
    return "unknown";
}

Result<BakeReport> Bake(const BakeRequest& request) {
    auto product = ProductOf(request);
    if (!product) return Base::Err(std::move(product).error());
    const std::string folder = request.buildDirectory + "/content/" + *product;
    auto bake = ReadBakeFile(folder + "/bake.json");
    if (!bake) return Base::Err(std::move(bake).error());
    const std::vector<std::string>& command = bake->command;
    // The assembly removes its own report first, but a build that fails before it runs would leave an earlier one.
    const std::string& reportPath = bake->report;
    if (auto removed = detail::RemoveIfPresent(reportPath); !removed) return Base::Err(std::move(removed).error());

    BakeReport report;
    report.product = *product;
    auto ended = Process::Run(command, [&](const std::string_view piece) { report.output += piece; });
    if (!ended) {
        return Base::Err(Fail(ErrorCode::BakeFailed, "the build could not start",
                              command[0] + ": " + Base::Describe(ended.error())));
    }
    auto present = detail::Exists(reportPath);
    if (!present) return Base::Err(std::move(present).error());
    if (*present) {
        auto entries = ReadReport(reportPath, report.output);
        if (!entries) return Base::Err(std::move(entries).error());
        report.entries = std::move(*entries);
    }
    if (ended->code != 0 || !*present) {
        return Base::Err(Fail(ErrorCode::BakeFailed,
                              *present ? "the build failed after the assembly" : "the build did not reach the assembly",
                              WithOutput("the build ended with " + ExitText(*ended), report.output)));
    }
    return report;
}

} // namespace asset_builder
