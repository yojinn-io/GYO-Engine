// What the developer mode records (client/DeveloperMode.hpp): the logs' names and which are removed, what the file does
// not say, where it stops, the program's log from its start to its end, and the Kernel's diagnostics in it.
#include <doctest/doctest.h>

// MSVC needs <ostream> for doctest to print std::string_view in CHECK.
#include <ostream>

#include "SaveFolder.hpp"

#include "object_fps_pvp/client/DeveloperMode.hpp"

#include "engine/base/Log.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/logging/JsonLines.hpp"
#include "engine/logging/JsonLinesFileSink.hpp"
#include "engine/logging/MemorySink.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace L = GYO::Engine::Logging;
namespace O = GYO::Engine::Orchestration;
namespace PC = object_fps_pvp::client;
using object_fps_pvp::test::SaveFolder;

const std::vector<std::string> kHomes{"/Users/kuro"};

L::Record Said(const std::string_view category, const std::string_view text) {
    return L::Record{.level = L::Level::Info, .category = category, .text = text, .wall = {1'700'000'000'000, 32400}, .monoNs = 123'456'789'012'345};
}

std::string LineOf(const L::Record& record) {
    std::string line;
    L::AppendJsonLine(line, record);
    return line;
}

// The categories' texts a sink was given, in order.
std::vector<std::string> TextsOf(const L::MemorySink& memory) {
    std::vector<std::string> texts;
    for (const L::StoredRecord& record : memory.Records()) texts.push_back(record.category + ": " + record.text);
    return texts;
}

std::vector<std::string> NamesIn(const std::filesystem::path& directory) {
    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) names.push_back(entry.path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

// ---- A World that drops Messages each frame, and breaks when it is told to.

struct Note final {
    std::int32_t value = 0;
};
struct Break final {
    bool now = false;
};
K::SystemResult SendNotes(K::MessageWriter<Note> notes) {
    for (std::int32_t i = 0; i < 5; ++i) notes.Send(Note{i});
    return {};
}
K::SystemResult ReadNotes(K::MessageReader<Note> notes) {
    static_cast<void>(notes.Read());
    return {};
}
K::SystemResult BreakIfAsked(K::Res<Break> broken) {
    if (broken->now) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "asked to break"));
    return {};
}
K::SystemOptions In(std::string name, std::string stage) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = "Main";
    mount.stage = std::move(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}
O::WorldDescription NotesWorld(std::string name) {
    O::WorldDescription world;
    world.name = std::move(name);
    world.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<Break>({.name = "Break"});
        r.Message<Note>({.name = "Note", .capacity = 2});
        r.AddSystem<&SendNotes>(In("SendNotes", "Update"));
        r.AddSystem<&ReadNotes>(In("ReadNotes", "PostUpdate"));
        r.AddSystem<&BreakIfAsked>(In("BreakIfAsked", "Last"));
    };
    world.prepare.push_back([](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        w.SetResource(Break{});
        return {};
    });
    return world;
}

} // namespace

TEST_CASE("client: developer mode: a program records only where its settings say so, and not in a test's run of so many frames") {
    PC::ClientSettings on;
    on.developerMode = true;
    CHECK_MESSAGE(!PC::DeveloperRecords(PC::ClientSettings{}, -1), "[pvp-dev-off]");
    CHECK_MESSAGE(PC::DeveloperRecords(on, -1), "[pvp-dev-on]");
    CHECK_MESSAGE(!PC::DeveloperRecords(on, 30), "[pvp-dev-not-in-tests]");
}

TEST_CASE("client: developer mode: the logs stand in the order they were made; past the newest ones the oldest go, and nothing that is no log") {
    const std::string first = PC::DeveloperLogName({2026, 9, 5, 7, 3, 9, {}}, 0x0a1f);
    CHECK_MESSAGE(first == "client-dev-20260905-070309-0a1f.jsonl", "[pvp-dev-log-name] " << first);
    const std::string second = PC::DeveloperLogName({2026, 9, 5, 7, 4, 0, {}}, 0);
    const std::string third = PC::DeveloperLogName({2026, 12, 1, 0, 0, 0, {}}, 0xffff);
    const std::vector<std::string> names{third, "settings.json", first, "client-dev-notes.jsonl", "client-dev-20260905-070309-0a1f.jsonl.bak", second,
                                         "client-dev-2026090x-070309-0a1f.jsonl", "client-dev-20260905-070309-0a1g.jsonl",
                                         "client-xxx-20260905-070309-0a1f.jsonl"};
    CHECK_MESSAGE((PC::LogsToRemove(names, 1) == std::vector<std::string>{first, second}), "[pvp-dev-log-oldest]");
    CHECK_MESSAGE(PC::LogsToRemove(names, 3).empty(), "[pvp-dev-log-kept]");
    CHECK_MESSAGE(PC::LogsToRemove(names, 9).empty(), "[pvp-dev-log-kept] fewer than are kept");
    CHECK((PC::LogsToRemove(names, 0) == std::vector<std::string>{first, second, third}));
    CHECK_MESSAGE(PC::DeveloperLogDirectory("/a/b/settings.json") == "/a/b/logs", "[pvp-dev-log-place]");
}

TEST_CASE("client: developer mode: the home directory is found from the user's data directory on each platform") {
    CHECK_MESSAGE(PC::HomeOf("/Users/kuro/Library/Application Support/GYO/object_fps_pvp") == "/Users/kuro", "[pvp-dev-home] macOS");
    CHECK_MESSAGE(PC::HomeOf("C:/Users/kuro/AppData/Roaming/GYO/object_fps_pvp") == "C:/Users/kuro", "[pvp-dev-home] Windows");
    CHECK_MESSAGE(PC::HomeOf("/home/kuro/.local/share/GYO/object_fps_pvp") == "/home/kuro", "[pvp-dev-home] Linux");
    for (const std::string_view none : {"", "GYO", "/home/kuro/.data/GYO/object_fps_pvp", "/.local/share/GYO/object_fps_pvp"}) {
        CHECK_MESSAGE(!PC::HomeOf(none).has_value(), "[pvp-dev-home-none] " << none);
    }
}

TEST_CASE("client: developer mode: the home is hidden wherever it stands in a text, whichever its separators and case") {
    CHECK_MESSAGE(PC::HideHomes("in /Users/kuro/game and /Users/kuro.", kHomes) == "in ~/game and ~.", "[pvp-dev-hide-all]");
    CHECK_MESSAGE(PC::HideHomes("/users/KURO/x", kHomes) == "~/x", "[pvp-dev-hide-case]");
    const std::vector<std::string> windows{"C:/Users/kuro"};
    CHECK_MESSAGE(PC::HideHomes("C:\\Users\\kuro\\x", windows) == "~\\x", "[pvp-dev-hide-separators]");
    CHECK_MESSAGE(PC::HideHomes("C:\\\\Users\\\\kuro\\\\x", windows) == "~\\\\x", "[pvp-dev-hide-separators] as JSON writes them");
    CHECK_MESSAGE(PC::HideHomes("/disk/kuro/x", {"/Users/kuro", "/disk/kuro"}) == "~/x", "[pvp-dev-hide-links]");
    // Anybody's: a file elsewhere than in the home, the path the program was built at.
    const std::string_view whole = "/Users/kuro";
    CHECK_MESSAGE(PC::HideHomes(whole.substr(0, whole.size() - 1), kHomes) == "/Users/~", "[pvp-dev-hide-boundary] a text ends where it says");
    CHECK_MESSAGE(PC::HideHomes("(/Users/kuroko/x)", kHomes) == "(/Users/~/x)", "[pvp-dev-hide-boundary] [pvp-dev-hide-names]");
    CHECK_MESSAGE(PC::HideHomes("D:\\Users\\Shiro Neko\\x: no", kHomes) == "D:\\Users\\~\\x: no", "[pvp-dev-hide-names]");
    CHECK_MESSAGE(PC::HideHomes("/run/media/kuro/USB; \"/home/shiro\"", kHomes) == "/run/media/~/USB; \"/home/~\"", "[pvp-dev-hide-names]");
    for (const std::string_view other : {"", "/kuro/x", "Users kuro", "/Users", "/Users/", "assets/homes/kuro"}) {
        CHECK_MESSAGE(PC::HideHomes(other, kHomes) == other, "[pvp-dev-hide-only] " << other);
    }
}

TEST_CASE("client: developer mode: no record reaches the file with the home in it: its text, its fields, a fatal one's lines") {
    const auto memory = std::make_shared<L::MemorySink>();
    PC::DeveloperLogSink sink(memory, kHomes);
    const std::array fields{L::Field{"path", "/Users/kuro/a"}, L::Field{"count", 3}, L::Field{"beside", "/Users/kuro/b"}};
    L::Record record = Said("game", "read /Users/kuro/save");
    record.fields = fields;
    sink.Write(record);
    const std::vector<L::StoredRecord> kept = memory->Records();
    REQUIRE(kept.size() == 1);
    CHECK_MESSAGE(kept[0].text == "read ~/save", "[pvp-dev-hide-text] " << kept[0].text);
    REQUIRE((kept[0].Find("path") != nullptr && kept[0].Find("count") != nullptr && kept[0].Find("beside") != nullptr));
    CHECK_MESSAGE((kept[0].Find("path")->text == "~/a" && kept[0].Find("beside")->text == "~/b"), "[pvp-dev-hide-fields]");
    CHECK((kept[0].Find("count")->intValue == 3 && kept[0].category == "game" && kept[0].monoNs == record.monoNs));
    record.level = L::Level::Fatal;
    CHECK(sink.WriteFatal(record, LineOf(record), "[game] fatal: read /Users/kuro/save\n"));
    REQUIRE((memory->FatalJsonLines().size() == 1 && memory->FatalTextLines().size() == 1));
    CHECK_MESSAGE(memory->FatalJsonLines()[0].find("kuro") == std::string::npos, "[pvp-dev-hide-fatal] " << memory->FatalJsonLines()[0]);
    CHECK_MESSAGE(memory->FatalTextLines()[0] == "[game] fatal: read ~/save\n", "[pvp-dev-hide-fatal]");
}

TEST_CASE("client: developer mode: SDL's lines past their limit are left out, told once and counted at the end; the game's go on, and a fatal one always") {
    const auto memory = std::make_shared<L::MemorySink>();
    const std::string gpu(100, 'g');
    // Two of SDL's lines of this length, not three; a short one would fit.
    PC::DeveloperLogSink sink(memory, kHomes, {.game = 100'000, .sdl = 3 * LineOf(Said("sdl.gpu", gpu)).size() - 1});
    for (int i = 0; i < 4; ++i) sink.Write(Said("sdl.gpu", gpu));
    sink.Write(Said("sdl", "s"));
    sink.Write(Said("game", "goes on"));
    sink.Write(Said("sdlx", "no part of SDL"));
    const std::string told = "object_fps_pvp: SDL's lines are at their limit: this file has no more of them";
    CHECK_MESSAGE((TextsOf(*memory) == std::vector<std::string>{"sdl.gpu: " + gpu, "sdl.gpu: " + gpu, told, "game: goes on", "sdlx: no part of SDL"}),
                  "[pvp-dev-limit-sdl] [pvp-dev-limit-told-once]");
    const L::Record last = Said("sdl.gpu", "device lost");
    CHECK(sink.WriteFatal(last, LineOf(last), "device lost\n"));
    CHECK_MESSAGE(memory->FatalJsonLines().size() == 1, "[pvp-dev-limit-fatal]");
    sink.Close();
    const std::vector<L::StoredRecord> all = memory->Records();
    CHECK_MESSAGE(all.back().text == "3 of SDL's lines were left out of this file", "[pvp-dev-limit-counted] " << all.back().text);
    CHECK_MESSAGE((all.back().level == L::Level::Warning && all.back().monoNs == 123'456'789'012'345), "[pvp-dev-limit-counted] as of the last one");

    const auto full = std::make_shared<L::MemorySink>();
    PC::DeveloperLogSink exact(full, kHomes, {.game = 0, .sdl = LineOf(Said("sdl.gpu", gpu)).size()});
    for (int i = 0; i < 2; ++i) exact.Write(Said("sdl.gpu", gpu));
    CHECK_MESSAGE((TextsOf(*full) == std::vector<std::string>{"sdl.gpu: " + gpu, told}), "[pvp-dev-limit-sdl] a line that takes the last byte is in");
}

TEST_CASE("client: developer mode: the game's lines have a limit of their own, and what is counted is what the file takes") {
    const auto memory = std::make_shared<L::MemorySink>();
    constexpr std::uint64_t kLimit = 20'000;
    PC::DeveloperLogSink sink(memory, kHomes, {.game = kLimit, .sdl = 1'000});
    const std::array fields{L::Field{"name", "a \"b\"\\"}, L::Field{"tick", 1234567}, L::Field{"on", true}};
    const std::array texts{std::string("slow frame: 123.4 ms (single player game)"), std::string(60, '"'), std::string(60, '\x01'), std::string("地図")};
    for (std::size_t i = 0; i < 400; ++i) {
        L::Record record = Said("object_fps_pvp", texts[i % texts.size()]);
        record.level = L::Level::Warning;
        record.world = "Simulation";
        if (i % 2 == 0) record.fields = fields;
        else record.world = {};
        sink.Write(record);
    }
    std::uint64_t bytes = 0;
    for (const L::StoredRecord& kept : memory->Records()) {
        L::Record record = Said(kept.category, kept.text);
        record.level = kept.level;
        record.world = kept.world;
        if (!kept.fields.empty()) record.fields = fields;
        bytes += LineOf(record).size();
    }
    CHECK_MESSAGE((bytes > kLimit && bytes < kLimit + 300), "[pvp-dev-limit-real] with the line that tells of it: " << bytes);
    sink.Write(Said("sdl.gpu", "goes on"));
    CHECK_MESSAGE(memory->Records().back().text == "goes on", "[pvp-dev-limit-apart]");
}

TEST_CASE("client: developer mode: the program's log is in a file of its own, without the home, whole at its end; ten are kept") {
    const SaveFolder home;
    const std::string data = home.root.generic_string() + "/.local/share/GYO/object_fps_pvp";
    const std::string directory = PC::DeveloperLogDirectory(data + "/settings.json");
    std::filesystem::create_directories(directory);
    std::vector<std::string> before;
    for (int second = 10; second < 22; ++second) {
        before.push_back(PC::DeveloperLogName({2020, 1, 1, 0, 0, second, {}}, 0));
        std::ofstream(std::filesystem::path(directory) / before.back()) << "old";
    }
    std::ofstream(std::filesystem::path(directory) / "mine.txt") << "the player's";
    std::string path;
    {
        const PC::DeveloperLog log = PC::StartDeveloperLog(directory, data);
        REQUIRE_MESSAGE(log.logger.has_value(), log.problem);
        path = log.path;
        Base::Log(Base::LogLevel::Debug, "object_fps_pvp", "the files are in " + data);
        Base::Log(Base::LogLevel::Warning, "sdl.gpu", "D3D12 WARNING");
    }
    const std::vector<std::string> names = NamesIn(directory);
    CHECK_MESSAGE(names.size() == PC::kLogsKept + 1, "[pvp-dev-log-ten] and the player's own file: " << names.size());
    const std::string own = std::filesystem::path(path).filename().string();
    for (const std::string& kept : {own, before.back(), before[3], std::string("mine.txt")}) {
        CHECK_MESSAGE(std::find(names.begin(), names.end(), kept) != names.end(), "[pvp-dev-log-ten] " << kept);
    }
    CHECK_MESSAGE(std::find(names.begin(), names.end(), before[2]) == names.end(), "[pvp-dev-log-ten] the oldest are gone");
    std::ifstream in(path, std::ios::binary);
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    REQUIRE_MESSAGE(lines.size() == 3, "[pvp-dev-log-file] every level, and the end: " << lines.size());
    CHECK_MESSAGE(lines[0].find("\"the files are in ~/.local/share/GYO/object_fps_pvp\"") != std::string::npos, "[pvp-dev-log-hidden] " << lines[0]);
    CHECK_MESSAGE(lines[1].find("\"category\":\"sdl.gpu\"") != std::string::npos, "[pvp-dev-log-file] " << lines[1]);
    CHECK_MESSAGE(lines[2].find("\"kind\":\"end\"") != std::string::npos, "[pvp-dev-log-file] " << lines[2]);
}

TEST_CASE("client: developer mode: a file is 20 MB at the most, 15 of the game's and 5 of SDL's") {
    const SaveFolder folder;
    const std::string path = folder.root.generic_string() + "/log.jsonl";
    {
        auto file = L::JsonLinesFileSink::Open(L::JsonLinesFileOptions{.path = path});
        REQUIRE(static_cast<bool>(file));
        PC::DeveloperLogSink sink(std::move(*file), kHomes);
        const std::string text(100'000, 'x');
        for (int i = 0; i < 160; ++i) sink.Write(Said("object_fps_pvp", text));
        for (int i = 0; i < 60; ++i) sink.Write(Said("sdl.gpu", text));
        sink.Close();
    }
    std::ifstream in(path, std::ios::binary);
    std::size_t game = 0;
    std::size_t sdl = 0;
    for (std::string line; std::getline(in, line);) (line.find("\"sdl.gpu\"") != std::string::npos ? sdl : game) += line.size() + 1;
    CHECK_MESSAGE((game > 14'800'000 && game < 15'001'000), "[pvp-dev-limit-file] the game's, with what is told of the limits: " << game);
    CHECK_MESSAGE((sdl > 4'800'000 && sdl <= 5'000'000), "[pvp-dev-limit-file] SDL's: " << sdl);
}

TEST_CASE("client: developer mode: where the log cannot be, the program goes on without: it says why, and installs none") {
    const SaveFolder home;
    const std::string data = home.root.generic_string() + "/.local/share/GYO/object_fps_pvp";
    const std::string inTheWay = home.root.generic_string() + "/logs";
    std::ofstream(std::filesystem::path(inTheWay)) << "a file";
    const PC::DeveloperLog none = PC::StartDeveloperLog(inTheWay, data);
    CHECK_MESSAGE((!none.logger.has_value() && !none.problem.empty() && none.path.empty()), "[pvp-dev-log-no-place]");
    const std::string directory = home.root.generic_string() + "/elsewhere";
    const PC::DeveloperLog unknown = PC::StartDeveloperLog(directory, std::nullopt);
    CHECK_MESSAGE((!unknown.logger.has_value() && !unknown.problem.empty()), "[pvp-dev-log-no-home] it could not be hidden");
    CHECK_MESSAGE(!std::filesystem::exists(directory), "[pvp-dev-log-no-home]");
    CHECK(!L::Installed());
}

TEST_CASE("client: developer mode: what each World's Kernel refused is in the log, a broken World's last too") {
    const auto memory = std::make_shared<L::MemorySink>();
    L::LoggerOptions options;
    options.sinks.push_back({.name = "memory", .sink = std::shared_ptr<L::Sink>(memory), .filter = {}});
    auto logger = L::Install(std::move(options));
    REQUIRE(static_cast<bool>(logger));
    O::ProductDescription description;
    description.name = "game";
    description.worlds.push_back(NotesWorld("Sim"));
    description.worlds.push_back(NotesWorld("Frame"));
    const std::vector<std::string> names = PC::ForwardDiagnostics(description);
    auto product = O::Product::Build(std::move(description), {});
    REQUIRE(static_cast<bool>(product));
    const auto worlds = [&memory] {
        std::vector<std::string> names;
        for (const L::StoredRecord& record : memory->Records()) {
            if (record.category == "kernel") names.push_back(record.world);
        }
        std::sort(names.begin(), names.end());
        return names;
    };
    REQUIRE(static_cast<bool>((*product)->RunFrame()));
    CHECK_MESSAGE((worlds() == std::vector<std::string>{"Frame", "Sim"}), "[pvp-dev-kernel] after the round of each");
    PC::TakeLastDiagnostics(**product, names);
    CHECK_MESSAGE(worlds().size() == 2, "[pvp-dev-kernel] taken once");
    memory->Clear();
    (*product)->World("Sim").GetWorld().ResourceMut<Break>()->now = true;
    CHECK(!(*product)->RunFrame());
    CHECK_MESSAGE(worlds().empty(), "[pvp-dev-kernel-broken] no round takes them any more");
    PC::TakeLastDiagnostics(**product, names);
    CHECK_MESSAGE((worlds() == std::vector<std::string>{"Sim"}), "[pvp-dev-kernel-broken]");
}
