#include "object_fps_pvp/client/DeveloperMode.hpp"

#include "gyo/GameConfig.hpp"

#include "engine/logging/ConsoleSink.hpp"
#include "engine/logging/JsonLines.hpp"
#include "engine/logging/JsonLinesFileSink.hpp"
#include "engine/os/Files.hpp"
#include "engine/world_logging/TakeKernelDiagnostics.hpp"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <random>
#include <span>
#include <utility>

namespace object_fps_pvp::client {

namespace Files = GYO::Engine::OS::Files;
namespace L = GYO::Engine::Logging;
namespace O = GYO::Engine::Orchestration;
namespace Process = GYO::Engine::OS::Process;

namespace {

constexpr std::string_view kNameForm = "client-dev-dddddddd-dddddd-xxxx.jsonl";  // d: a digit, x: a hex digit

bool IsLogName(const std::string_view name) {
    if (name.size() != kNameForm.size()) return false;
    // The form's own letters end where its digits begin.
    constexpr std::size_t kDigitsFrom = std::string_view("client-dev-").size();
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char form = kNameForm[i];
        const bool digit = name[i] >= '0' && name[i] <= '9';
        const bool place = i >= kDigitsFrom && (form == 'd' || form == 'x');
        const bool fits = !place ? name[i] == form : digit || (form == 'x' && name[i] >= 'a' && name[i] <= 'f');
        if (!fits) return false;
    }
    return true;
}

bool IsSeparator(const char c) { return c == '/' || c == '\\'; }
char Lower(const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// How much of text, from its start, is path; 0: it does not start with it.
std::size_t LengthOfPath(const std::string_view text, const std::string_view path) {
    std::size_t at = 0;
    for (const char c : path) {
        if (at >= text.size()) return 0;
        if (IsSeparator(c)) {
            if (!IsSeparator(text[at])) return 0;
            while (at < text.size() && IsSeparator(text[at])) ++at;
        } else {
            if (Lower(text[at]) != Lower(c)) return 0;
            ++at;
        }
    }
    return at;
}

// Whether c after a home makes it another, longer name ("/Users/kuro" is not the home in "/Users/kuroko").
bool GoesOn(const char c) {
    return (c >= '0' && c <= '9') || (Lower(c) >= 'a' && Lower(c) <= 'z') || c == '_' || c == '-' || static_cast<unsigned char>(c) >= 0x80;
}

// A record as the file has it: its own copies of what was changed. The record's views are into it.
class HiddenRecord final {
public:
    HiddenRecord(const L::Record& record, const std::vector<std::string>& homes)
        : text_(HideHomes(record.text, homes)), fields_(record.fields.begin(), record.fields.end()), record_(record) {
        // Room for all first: a string that moves takes its characters along.
        values_.reserve(fields_.size());
        for (L::Field& field : fields_) {
            if (field.value.GetType() != L::FieldValue::Type::String) continue;
            values_.push_back(HideHomes(field.value.AsString(), homes));
            field.value = L::FieldValue(std::string_view(values_.back()));
        }
        record_.text = text_;
        record_.fields = fields_;
    }
    HiddenRecord(const HiddenRecord&) = delete;
    HiddenRecord& operator=(const HiddenRecord&) = delete;
    [[nodiscard]] const L::Record& Get() const { return record_; }

private:
    std::string text_;
    std::vector<std::string> values_;
    std::vector<L::Field> fields_;
    L::Record record_;
};

bool IsSdls(const std::string_view category) { return category == "sdl" || category.starts_with("sdl."); }

} // namespace

bool DeveloperRecords(const ClientSettings& settings, const std::int64_t frames) { return settings.developerMode && frames < 0; }

std::string DeveloperLogDirectory(const std::string_view settingsPath) {
    const std::size_t name = settingsPath.rfind('/');
    return std::string(settingsPath.substr(0, name == std::string_view::npos ? 0 : name + 1)) + "logs";
}

std::string DeveloperLogName(const Process::LocalTime& at, const std::uint16_t tail) {
    std::array<char, 96> name{};
    std::snprintf(name.data(), name.size(), "client-dev-%04d%02d%02d-%02d%02d%02d-%04x.jsonl", at.year, at.month, at.day, at.hour, at.minute,
                  at.second, static_cast<unsigned>(tail));
    return name.data();
}

std::vector<std::string> LogsToRemove(std::vector<std::string> names, const std::size_t kept) {
    std::erase_if(names, [](const std::string& name) { return !IsLogName(name); });
    std::sort(names.begin(), names.end());
    names.resize(names.size() - std::min(names.size(), kept));
    return names;
}

std::optional<std::string> HomeOf(const std::string_view userDataDirectory) {
    // <base>/<organization>/<application>
    std::string_view base = userDataDirectory;
    for (int part = 0; part < 2; ++part) {
        const std::size_t name = base.rfind('/');
        base = base.substr(0, name == std::string_view::npos ? 0 : name);
    }
    bool known = false;
    for (const std::string_view inHome : {"/Library/Application Support", "/AppData/Roaming", "/.local/share"}) {
        if (known || !base.ends_with(inHome)) continue;
        base.remove_suffix(inHome.size());
        known = true;
    }
    // Nothing of a path left: it would be found in every text.
    if (!known || base.find_first_not_of('/') == std::string_view::npos) return std::nullopt;
    return std::string(base);
}

std::string HideHomes(const std::string_view text, const std::vector<std::string>& homes) {
    std::string hidden;
    hidden.reserve(text.size());
    for (std::size_t at = 0; at < text.size();) {
        const std::string_view rest = text.substr(at);
        std::size_t home = 0;
        for (const std::string& candidate : homes) {
            const std::size_t length = LengthOfPath(rest, candidate);
            if (length != 0 && (length == rest.size() || !GoesOn(rest[length]))) home = length;
        }
        if (home != 0) {
            hidden += '~';
            at += home;
            continue;
        }
        std::size_t parent = 0;
        for (const std::string_view names : {"/Users/", "/home/", "/media/"}) parent = std::max(parent, LengthOfPath(rest, names));
        if (parent == 0) {
            hidden += text[at++];
            continue;
        }
        // A name may have spaces in it: it goes on to what no path has inside a name.
        hidden += rest.substr(0, parent);
        const std::size_t end = std::min(rest.find_first_of("/\\\"':;,()<>|\n", parent), rest.size());
        if (end != parent) hidden += '~';
        at += end;
    }
    return hidden;
}

DeveloperLogSink::DeveloperLogSink(std::shared_ptr<L::Sink> file, std::vector<std::string> homes, const DeveloperLogLimits limits)
    : file_(std::move(file)), homes_(std::move(homes)), parts_{Part{.name = "the game's", .limit = limits.game}, Part{.name = "SDL's", .limit = limits.sdl}} {}

void DeveloperLogSink::Write(const L::Record& record) noexcept {
    try {
        const HiddenRecord hidden(record, homes_);
        // Its line, as the file will have it: formatted here once more, which only the developer mode pays for.
        std::string line;
        L::AppendJsonLine(line, hidden.Get());
        const std::uint64_t bytes = line.size();
        Part& part = parts_[IsSdls(record.category) ? 1 : 0];
        Part told;
        {
            const std::scoped_lock lock(mutex_);
            // Once one was left out, a shorter one that would fit is left out too: the file does not have holes.
            if (part.leftOut == 0 && part.used + bytes <= part.limit) {
                part.used += bytes;
            } else {
                ++part.leftOut;
                part.wall = record.wall;
                part.monoNs = record.monoNs;
                told = part;
            }
        }
        if (told.leftOut == 0) file_->Write(hidden.Get());
        if (told.leftOut == 1) Tell(told, std::string(told.name) + " lines are at their limit: this file has no more of them");
    } catch (...) {
        // No memory for the copies: the record is lost, rather than written as it came.
    }
}

bool DeveloperLogSink::WriteFatal(const L::Record& record, const std::string_view jsonLine, const std::string_view textLine) noexcept {
    try {
        const HiddenRecord hidden(record, homes_);
        return file_->WriteFatal(hidden.Get(), HideHomes(jsonLine, homes_), HideHomes(textLine, homes_));
    } catch (...) {
        return false;
    }
}

bool DeveloperLogSink::Flush(const std::chrono::steady_clock::time_point deadline) noexcept { return file_->Flush(deadline); }

void DeveloperLogSink::Close() noexcept {
    try {
        std::array<Part, 2> parts;
        {
            const std::scoped_lock lock(mutex_);
            parts = parts_;
        }
        for (const Part& part : parts) {
            if (part.leftOut != 0) Tell(part, std::to_string(part.leftOut) + " of " + std::string(part.name) + " lines were left out of this file");
        }
    } catch (...) {
        // The file still has to be closed.
    }
    file_->Close();
}

void DeveloperLogSink::Tell(const Part& part, const std::string_view text) noexcept {
    file_->Write(L::Record{.level = L::Level::Warning, .category = GYO_GAME_ID, .text = text, .wall = part.wall, .monoNs = part.monoNs});
}

DeveloperLog StartDeveloperLog(const std::string& directory, const std::optional<std::string>& userDataDirectory) {
    DeveloperLog log;
    const std::optional<std::string> home = userDataDirectory ? HomeOf(*userDataDirectory) : std::nullopt;
    if (!home) {
        log.problem = "the home directory is not known, so the file could not hide it";
        return log;
    }
    std::vector<std::string> homes{*home};
    // The OS may say a path with its links followed (the program's own, on macOS).
    if (auto resolved = Files::ResolvedPath(*home); resolved && *resolved != *home) homes.push_back(std::move(*resolved));

    const auto now = Process::ToLocalTime(std::chrono::system_clock::now());
    if (!now) {
        log.problem = GYO::Engine::Base::Describe(now.error());
        return log;
    }
    if (auto made = Files::CreateDirectories(directory); !made) {
        log.problem = GYO::Engine::Base::Describe(made.error());
        return log;
    }
    const std::string name = DeveloperLogName(*now, static_cast<std::uint16_t>(std::random_device{}()));
    const std::string path = directory + "/" + name;
    auto file = L::JsonLinesFileSink::Open(L::JsonLinesFileOptions{.path = path});
    if (!file) {
        log.problem = GYO::Engine::Base::Describe(file.error());
        return log;
    }
    // All levels, as Base::Log writes them all where no Logger is.
    const L::SinkFilter all{.minimum = L::Level::Trace};
    L::LoggerOptions options;
    options.sinks.push_back(L::SinkSetup{.name = "console", .sink = std::shared_ptr<L::Sink>(std::make_shared<L::ConsoleSink>()), .filter = all});
    options.sinks.push_back(L::SinkSetup{
        .name = "file", .sink = std::shared_ptr<L::Sink>(std::make_shared<DeveloperLogSink>(std::move(*file), std::move(homes))), .filter = all});
    auto logger = L::Install(std::move(options));
    if (!logger) {
        log.problem = GYO::Engine::Base::Describe(logger.error());
        return log;
    }
    log.logger.emplace(std::move(*logger));
    log.path = path;

    // The new one stands apart from the rest: a clock set back would make it the oldest.
    auto names = Files::ListDirectory(directory);
    if (!names) return log;
    std::erase(*names, name);
    // One another program has open stays where it cannot be removed (Windows); the next start tries again.
    for (const std::string& old : LogsToRemove(std::move(*names), kLogsKept - 1)) (void)Files::RemoveFile(directory + "/" + old);
    return log;
}

std::vector<std::string> ForwardDiagnostics(O::ProductDescription& product) {
    std::vector<std::string> names;
    for (O::WorldDescription& world : product.worlds) {
        world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
            inner(setup);
            GYO::Engine::WorldLogging::ForwardKernelDiagnostics(setup);
        };
        names.push_back(world.name);
    }
    return names;
}

void TakeLastDiagnostics(O::Product& product, const std::vector<std::string>& worlds) {
    for (const std::string& name : worlds) {
        if (product.HasWorld(name)) (void)GYO::Engine::WorldLogging::TakeKernelDiagnostics(product.World(name).GetWorld());
    }
}

std::string DeveloperModeNote(const present::UiLines& lines, const std::string_view settingsPath) {
    if (settingsPath.empty()) return {};
    return present::Say(lines, present::UiLine::SettingsDeveloperOn, {{"folder", DeveloperLogDirectory(settingsPath)}}).value_or(std::string());
}

} // namespace object_fps_pvp::client
