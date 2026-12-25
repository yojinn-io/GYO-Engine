#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>

// Which of a message's repetitions are worth a line. A GPU's validation says the same thing every frame: written each
// time it would bury the rest of the log, written once it would look like something that happened once.

namespace GYO::Plugins::SDL {

class RepeatedMessages final {
public:
    // Bounds the memory. When as many different messages were seen, all counts start again: a message may then be
    // written once more than needed, but one never seen before is always written.
    static constexpr std::size_t kMostMessages = 1024;

    // Counts the message once more; how many times it has come.
    std::uint64_t Count(std::string message) {
        if (counts_.size() >= kMostMessages && !counts_.contains(message)) counts_.clear();
        return ++counts_[std::move(message)];
    }

    // The 1st, 10th, 100th... time: the first is never lost and the lines still show how often it comes.
    [[nodiscard]] static constexpr bool WorthALine(std::uint64_t times) noexcept {
        while (times >= 10 && times % 10 == 0) times /= 10;
        return times == 1;
    }

private:
    std::unordered_map<std::string, std::uint64_t> counts_;
};

} // namespace GYO::Plugins::SDL
