#include "object_fps_pvp/client/Console.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace {

constexpr char Lower(const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool SameName(const std::string_view a, const std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const char x, const char y) { return Lower(x) == Lower(y); });
}

std::string_view HelpOf(const ConsoleEntry& entry) {
    return std::visit([](const auto& e) { return e.help; }, entry);
}

std::vector<std::string_view> Words(std::string_view line) {
    std::vector<std::string_view> words;
    while (true) {
        const std::size_t from = line.find_first_not_of(' ');
        if (from == std::string_view::npos) return words;
        const std::size_t to = std::min(line.find(' ', from), line.size());
        words.push_back(line.substr(from, to - from));
        line.remove_prefix(to);
    }
}

std::string Described(const ConsoleEntry& entry) { return std::string(NameOf(entry)) + "  -  " + std::string(HelpOf(entry)); }

void Help(const ConsoleCall& call) {
    if (call.arguments.empty()) {
        for (const ConsoleEntry& entry : call.registry.Entries()) call.log.Print(Described(entry));
        return;
    }
    const ConsoleEntry* found = call.registry.Find(call.arguments.front());
    call.log.Print(found != nullptr ? Described(*found) : "ありません: " + std::string(call.arguments.front()));
}

// Whether it set the variable to 1.
bool RunVariable(const ConsoleVariable& variable, const std::span<const std::string_view> arguments, const bool allowed, ClientSettings& settings,
                 ConsoleLog& log) {
    const auto digit = [](const bool on) { return std::string(on ? "1" : "0"); };
    const std::string name(variable.name);
    if (arguments.empty()) {
        log.Print(name + " = " + digit(settings.*variable.value) + "（既定 " + digit(ClientSettings{}.*variable.value) + "）  " +
                  std::string(variable.help));
    } else if (!allowed) {
        log.Print(name + " は、このゲームでは変えられません");
    } else if (arguments.size() != 1 || (arguments.front() != "0" && arguments.front() != "1")) {
        log.Print(name + " の値は 0 か 1 です");
    } else {
        settings.*variable.value = arguments.front() == "1";
        log.Print(name + " = " + digit(settings.*variable.value));
        return settings.*variable.value;
    }
    return false;
}

} // namespace

// ---- ConsoleLog

void ConsoleLog::Print(std::string line) {
    lines_.push_back(std::move(line));
    if (lines_.size() > kLines) lines_.pop_front();
    back_ = 0;
}

void ConsoleLog::Clear() {
    lines_.clear();
    back_ = 0;
}

std::string ConsoleLog::View(const std::size_t rows) const {
    const std::size_t end = lines_.size() - back_;
    std::string view;
    for (std::size_t i = end > rows ? end - rows : 0; i < end; ++i) {
        if (!view.empty()) view += '\n';
        view += lines_[i];
    }
    return view;
}

void ConsoleLog::Scroll(const int lines, const std::size_t rows) {
    const auto most = static_cast<std::ptrdiff_t>(lines_.size() > rows ? lines_.size() - rows : 0);
    back_ = static_cast<std::size_t>(std::clamp(static_cast<std::ptrdiff_t>(back_) + lines, std::ptrdiff_t{0}, most));
}

// ---- ConsoleRegistry

std::string_view NameOf(const ConsoleEntry& entry) {
    return std::visit([](const auto& e) { return e.name; }, entry);
}

void ConsoleRegistry::Add(ConsoleEntry entry) {
    GYO_ASSERT(Find(NameOf(entry)) == nullptr && "a console name is one entry's");
    entries_.push_back(std::move(entry));
}

const ConsoleEntry* ConsoleRegistry::Find(const std::string_view name) const {
    const auto found = std::find_if(entries_.begin(), entries_.end(), [name](const ConsoleEntry& entry) { return SameName(NameOf(entry), name); });
    return found != entries_.end() ? &*found : nullptr;
}

ConsoleRegistry DeveloperRegistry() {
    ConsoleRegistry registry;
    registry.Add(ConsoleVariable{"show_hitboxes", "ほかのプレイヤーと的の、弾が当たる形を赤い枠で見せる。自分には出ない（0/1）", ConsoleAccess::WhenAllowed,
                                 &ClientSettings::showHitShapes, ConsoleCheck{&CheckTargets::hitShapes, present::UiLine::ConsoleNoHitShapes}});
    registry.Add(ConsoleVariable{"show_usables", "操作できる物を黄の枠、いま E で使える物を緑の枠で見せる（0/1）", ConsoleAccess::WhenAllowed,
                                 &ClientSettings::showInteractables, ConsoleCheck{&CheckTargets::interactables, present::UiLine::ConsoleNoUsables}});
    // Numbers of the machine, nothing of the game: the player's in any game.
    registry.Add(ConsoleVariable{"show_performance", "フレームレートなど、性能の数字を右上に見せる（0/1）", ConsoleAccess::Always,
                                 &ClientSettings::performanceOverlay});
    registry.Add(ConsoleVariable{"developer", "開発者モード（0/1）。0 にすると、次は設定の画面で入れるまで、コンソールは開かない", ConsoleAccess::Always,
                                 &ClientSettings::developerMode});
    registry.Add(ConsoleCommand{"help", "使える名前を並べる。help 名前 で一つだけ", Help});
    registry.Add(ConsoleCommand{"clear", "表示を消す", [](const ConsoleCall& call) { call.log.Clear(); }});
    return registry;
}

// ---- Running and completing

const ConsoleVariable* RunConsoleLine(const ConsoleRegistry& registry, const DeveloperRights& rights, const std::string_view line,
                                      ClientSettings& settings, ConsoleLog& log) {
    const std::vector<std::string_view> words = Words(line);
    if (words.empty()) return nullptr;
    log.Print("] " + std::string(line));
    const ConsoleEntry* entry = registry.Find(words.front());
    if (entry == nullptr) {
        log.Print("ありません: " + std::string(words.front()) + "（help で一覧）");
        return nullptr;
    }
    const std::span<const std::string_view> arguments = std::span(words).subspan(1);
    if (const auto* variable = std::get_if<ConsoleVariable>(entry)) {
        return RunVariable(*variable, arguments, variable->access == ConsoleAccess::Always || rights.checks, settings, log) ? variable : nullptr;
    }
    std::get<ConsoleCommand>(*entry).run(ConsoleCall{arguments, registry, log});
    return nullptr;
}

std::string CompleteConsoleName(const ConsoleRegistry& registry, const std::string_view text, ConsoleLog& log) {
    std::vector<std::string_view> matches;
    for (const ConsoleEntry& entry : registry.Entries()) {
        const std::string_view name = NameOf(entry);
        if (!text.empty() && name.size() >= text.size() && SameName(name.substr(0, text.size()), text)) matches.push_back(name);
    }
    if (matches.empty()) return std::string(text);
    if (matches.size() == 1) return std::string(matches.front()) + " ";
    std::string_view common = matches.front();
    for (const std::string_view name : matches) {
        const auto [end, other] = std::mismatch(common.begin(), common.end(), name.begin(), name.end());
        common = common.substr(0, static_cast<std::size_t>(end - common.begin()));
        log.Print("  " + std::string(name));
    }
    return std::string(common);
}

// ---- ConsoleLine

void ConsoleLine::Insert(const std::string_view text) {
    for (const char c : text) {
        if (c < ' ' || c > '}' || c == '`' || text_.size() >= kLength) continue;
        text_.insert(text_.begin() + static_cast<std::ptrdiff_t>(cursor_), c);
        ++cursor_;
    }
}

void ConsoleLine::Backspace() {
    if (cursor_ == 0) return;
    --cursor_;
    Delete();
}

void ConsoleLine::Delete() {
    if (cursor_ < text_.size()) text_.erase(cursor_, 1);
}

void ConsoleLine::Set(std::string text) {
    text_ = std::move(text);
    cursor_ = text_.size();
}

std::string ConsoleLine::Shown(const std::string_view composition) const {
    std::string shown = "] " + text_.substr(0, cursor_);
    if (!composition.empty()) shown += "[" + std::string(composition) + "]";
    return shown + "|" + text_.substr(cursor_);
}

// ---- ConsoleHistory

void ConsoleHistory::Add(std::string line) {
    if (lines_.empty() || lines_.back() != line) lines_.push_back(std::move(line));
    if (lines_.size() > kLines) lines_.pop_front();
    at_ = lines_.size();
}

std::optional<std::string> ConsoleHistory::Previous() {
    if (at_ == 0) return std::nullopt;
    return lines_[--at_];
}

std::optional<std::string> ConsoleHistory::Next() {
    if (at_ == lines_.size()) return std::nullopt;
    ++at_;
    return at_ == lines_.size() ? std::string() : lines_[at_];
}

} // namespace object_fps_pvp::client
