#include "editor/assets/FbxPaths.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <utility>

namespace editor::assets {
namespace {

constexpr std::string_view kBinary = "Kaydara FBX Binary  ";
constexpr std::size_t kVersionAt = 23;
constexpr std::size_t kHeaderBytes = 27;
constexpr int kDeepest = 32; // as the loader has it
constexpr std::uint64_t kLongVersion = 7500; // from it on the lengths have eight bytes

// A text in the file, and the node it is in.
struct Text final {
    std::size_t at = 0;
    std::size_t size = 0;
    std::string_view node;
};

bool IsWord(const char one) { return (one >= 'a' && one <= 'z') || (one >= 'A' && one <= 'Z') || (one >= '0' && one <= '9'); }
bool IsSlash(const char one) { return one == '/' || one == '\\'; }

// Every text of a binary file: nodes in nodes, each with where it ends, its values and its name; each value a letter for
// its type and then itself.
class Binary final {
public:
    explicit Binary(const std::string_view file) : file_(file), isLong_(Number(kVersionAt, 4) >= kLongVersion) {}

    [[nodiscard]] std::optional<std::vector<Text>> Read() {
        std::size_t at = kHeaderBytes;
        while (at < file_.size() && !isOver_) at = Node(at, file_.size(), 0);
        return isOver_ && !isWrong_ ? std::optional(std::move(texts_)) : std::nullopt;
    }

private:
    [[nodiscard]] std::uint64_t Number(const std::size_t at, const std::size_t bytes) {
        if (at > file_.size() || bytes > file_.size() - at) {
            isWrong_ = isOver_ = true;
            return 0;
        }
        std::uint64_t number = 0;
        for (std::size_t index = bytes; index-- > 0;) number = number << 8U | static_cast<unsigned char>(file_[at + index]);
        return number;
    }

    // Where the next one begins. One that ends at 0 is the last of its list.
    std::size_t Node(const std::size_t at, const std::size_t last, const int depth) {
        const std::size_t wide = isLong_ ? 8 : 4;
        const std::uint64_t end = Number(at, wide);
        const std::uint64_t values = Number(at + wide, wide);
        const std::uint64_t valueBytes = Number(at + 2 * wide, wide);
        const std::size_t nameBytes = Number(at + 3 * wide, 1);
        const std::size_t name = at + 3 * wide + 1;
        if (end == 0) {
            isOver_ = true;
            return name;
        }
        const std::size_t first = name + nameBytes;
        if (isWrong_ || depth > kDeepest || end > last || first > end || valueBytes > end - first) return Wrong();
        std::size_t value = first;
        for (std::uint64_t index = 0; index < values && !isWrong_; ++index) value = Value(value, file_.substr(name, nameBytes));
        if (value != first + valueBytes) return Wrong();
        while (value < end && !isOver_) value = Node(value, end, depth + 1);
        if (isWrong_ || value != end) return Wrong();
        isOver_ = false; // that was the end of its own list
        return value;
    }

    std::size_t Value(const std::size_t at, const std::string_view node) {
        const char type = static_cast<char>(Number(at, 1));
        const std::size_t value = at + 1;
        if (type == 'S' || type == 'R') {
            const std::size_t size = Number(value, 4);
            if (isWrong_ || size > file_.size() - value - 4) return Wrong();
            texts_.push_back({value + 4, size, node});
            return value + 4 + size;
        }
        constexpr std::array<std::pair<char, std::size_t>, 8> kSizes{{{'C', 1}, {'B', 1}, {'Z', 1}, {'Y', 2}, {'I', 4}, {'F', 4}, {'D', 8}, {'L', 8}}};
        if (const auto one = std::ranges::find(kSizes, type, &std::pair<char, std::size_t>::first); one != kSizes.end()) return value + one->second;
        // A list: how many, whether it is packed, and how long it is then.
        const std::size_t each = type == 'b' || type == 'c' ? 1 : type == 'f' || type == 'i' ? 4 : type == 'd' || type == 'l' ? 8 : 0;
        if (each == 0) return Wrong();
        const std::uint64_t count = Number(value, 4);
        const bool isPacked = Number(value + 4, 4) != 0;
        const std::uint64_t packed = Number(value + 8, 4);
        return value + 12 + (isPacked ? packed : count * each);
    }

    std::size_t Wrong() {
        isWrong_ = isOver_ = true;
        return file_.size();
    }

    std::string_view file_;
    std::vector<Text> texts_;
    bool isWrong_ = false;
    bool isOver_ = false;
    bool isLong_;
};

// Every text of a file that is written as one: what is in quotes, and the remarks, which go to the end of their lines.
std::vector<Text> TextsOfWritten(const std::string_view file) {
    std::vector<Text> texts;
    std::string_view node;
    std::size_t line = 0;
    bool isNamed = false; // what comes first in the line is the node's name
    for (std::size_t at = file.find_first_of("\";:\n"); at < file.size(); at = file.find_first_of("\";:\n", at)) {
        const char one = file[at];
        if (one == '"' || one == ';') {
            const std::size_t close = std::min(file.find(one == ';' ? '\n' : '"', at + 1), file.size());
            texts.push_back({at + 1, close - at - 1, one == ';' ? std::string_view() : node});
            at = one == ';' ? close : close + 1;
            isNamed = true;
            continue;
        }
        if (one == ':' && !isNamed) {
            const std::size_t first = std::min(file.find_first_not_of(" \t\r", line), at);
            node = file.substr(first, at - first);
        }
        isNamed = one == ':';
        line = ++at;
    }
    return texts;
}

std::optional<std::vector<Text>> TextsOf(const std::string_view file) {
    if (file.starts_with(kBinary)) return Binary(file).Read();
    return file.find("FBX") == std::string_view::npos ? std::nullopt : std::optional(TextsOfWritten(file));
}

constexpr std::array<std::string_view, 5> kRoots{"/Users/", "/home/", "/Volumes/", "/mnt/", "/media/"};

// A place on a computer; not one that is told from where the file is.
bool HasPath(const std::string_view text) {
    if (text.starts_with("\\\\") || text.find("file://") != std::string_view::npos) return true;
    for (std::size_t at = 0; at + 2 < text.size(); ++at) {
        if (text[at + 1] == ':' && IsSlash(text[at + 2]) && IsWord(text[at]) && (text[at] > '9') && (at == 0 || !IsWord(text[at - 1]))) return true;
    }
    return std::ranges::any_of(kRoots, [&](const std::string_view root) {
        for (std::size_t at = text.find(root); at != std::string_view::npos; at = text.find(root, at + 1)) {
            if (at == 0 || !(IsWord(text[at - 1]) || text[at - 1] == '.' || text[at - 1] == '_' || text[at - 1] == '-')) return true;
        }
        return false;
    });
}

// Whose folder it goes through; not one that every computer has.
void AddAccounts(const std::string_view text, std::set<std::string, std::less<>>& accounts) {
    for (const std::string_view folder : {"Users", "home"}) {
        for (std::size_t at = text.find(folder); at != std::string_view::npos; at = text.find(folder, at + 1)) {
            const std::size_t name = at + folder.size() + 1;
            if (at == 0 || !IsSlash(text[at - 1]) || name >= text.size() || !IsSlash(text[name - 1])) continue;
            const std::size_t end = text.find_first_of("/\\", name);
            const std::string_view account = text.substr(name, end == std::string_view::npos ? 0 : end - name);
            if (!account.empty() && account != "Shared" && account != "Public") accounts.emplace(account);
        }
    }
}

// Where the name is on its own in the text; npos: nowhere.
std::size_t FindWord(const std::string_view text, const std::string_view word, std::size_t at = 0) {
    for (at = text.find(word, at); at != std::string_view::npos; at = text.find(word, at + 1)) {
        const std::size_t end = at + word.size();
        const bool isCutBefore = at > 0 && IsWord(text[at - 1]) && IsWord(word.front());
        const bool isCutAfter = end < text.size() && IsWord(text[end]) && IsWord(word.back());
        if (!isCutBefore && !isCutAfter) return at;
    }
    return at;
}

// What something is called, which is written with its class: as "Hand", 0, 1, "Model", or as "Model::Hand". None for a text
// that is no name of anything a model keeps.
std::optional<std::string_view> NameIn(const std::string_view text, const std::string_view node) {
    if (node != "Model" && node != "Material" && node != "AnimationStack") return std::nullopt;
    constexpr std::string_view kBetween("\0\1", 2);
    if (const std::size_t at = text.find(kBetween); at != std::string_view::npos) return text.substr(0, at);
    const std::size_t at = text.find("::");
    return at == std::string_view::npos ? std::nullopt : std::optional(text.substr(at + 2));
}

} // namespace

std::optional<WithoutPaths> BlankPaths(const std::string_view fbx) {
    const auto texts = TextsOf(fbx);
    if (!texts) return std::nullopt;
    std::set<std::string, std::less<>> accounts;
    for (const Text& one : *texts) {
        if (const std::string_view text = fbx.substr(one.at, one.size); HasPath(text)) AddAccounts(text, accounts);
    }
    WithoutPaths without{.bytes = std::string(fbx)};
    for (const Text& one : *texts) {
        const std::string_view text = fbx.substr(one.at, one.size);
        const bool isPath = HasPath(text);
        const bool hasAccount = std::ranges::any_of(accounts, [&](const std::string& account) { return FindWord(text, account) != std::string_view::npos; });
        if (!isPath && !hasAccount) continue;
        // What the model finds its picture by is the author's to change as well.
        const bool isPicture = !isPath && (one.node == "RelativeFilename" || one.node == "FileName" || one.node == "Filename");
        if (const auto name = isPicture ? std::optional(text) : NameIn(text, one.node)) {
            if (std::ranges::find(without.named, *name) == without.named.end()) without.named.emplace_back(*name);
            continue;
        }
        ++without.count;
        if (isPath) {
            without.bytes.replace(one.at, one.size, one.size, '_');
            continue;
        }
        for (const std::string& account : accounts) {
            for (std::size_t at = FindWord(text, account); at != std::string_view::npos; at = FindWord(text, account, at + 1)) without.bytes.replace(one.at + at, account.size(), account.size(), '_');
        }
    }
    return without;
}

} // namespace editor::assets
