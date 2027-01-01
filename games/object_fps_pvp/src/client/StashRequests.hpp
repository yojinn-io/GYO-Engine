#pragma once

// The requests that move items between the World and the player's stash, or out of a merchant's shelf (world::
// CrossesTheWorld), from when they are asked to when what came of them is taken: the one place that knows which are not
// answered yet. The items of a TakeOut have left the stash already, so its request may not be lost with a World, as the
// inventory's moves may: this object is the Product's (ClientExchange), and outlives every World.
//
//   Asked      by the Frame World; not sent yet, so certainly not carried out
//   Sent       by the Sim (or Solo) World; it may have been carried out
//   Again      sent by a World that is gone: the next Sim World of the same match asks it anew, with the same number and the
//              same World of the match (the Match carries a number out once). A Sim World of another match drops it: what
//              became of it is not known, so its items are not given back
//   Answered   what came of it waits for the Frame World, which takes it once

#include "object_fps_pvp/client/Merchants.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// The quest; how many of each it asks for there were as it was asked (QuestStatus::have), which the board shows until it is
// over, whatever closed the page meanwhile; and the pieces of the stash given with what is asked out of the World.
struct AskedDelivery final {
    std::string quest;
    std::vector<QuestCount> have;
    std::vector<QuestPiece> stashed;
};
// A request as the Frame World asks it: its number is given by StashRequests::Ask; the World and the match are those of the
// picture its ids are from. place: of a TakeOut, where in the stash its item was. delivery: of a PutAway, what its items are
// delivered for (none: put away and no more). take: of a Give, the offer counted as taken before it was asked (none: one that
// is not counted). The authority knows of neither.
struct StashAsked final {
    world::ItemRequest request;
    std::uint64_t match = 0;
    std::size_t place = 0;
    std::optional<AskedDelivery> delivery{};
    std::optional<LimitedTake> take{};
};
// What became of a delivery whose items came back out of the World (TakeStashAnswers).
enum class DeliveryEnd : std::uint8_t {
    Delivered = 1,
    PutAway,     // it could not be delivered any more: the items are in the stash
    NotWritten,  // the save did not take the change
};
struct StashAnswer final {
    StashAsked asked;
    world::ItemRequestResult result;
    std::optional<DeliveryEnd> end{};
};

// The first number of one who asks, drawn at random: a Client run again does not reuse its numbers, nor any World those of
// another (the Match keeps what it did by them).
inline std::uint64_t FirstRequestNumber() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) | device();
}

class StashRequests final {
public:
    // The request's number.
    std::uint64_t Ask(StashAsked asked) {
        const std::lock_guard<std::mutex> lock(lock_);
        asked.request.request = next_++;
        entries_.push_back(Entry{std::move(asked)});
        return entries_.back().asked.request.request;
    }
    // Whether one is not over yet: what came of it not taken.
    [[nodiscard]] bool Waiting() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return !entries_.empty();
    }
    [[nodiscard]] bool Waiting(const std::uint64_t request) const {
        const std::lock_guard<std::mutex> lock(lock_);
        return std::ranges::any_of(entries_, [&](const Entry& entry) { return entry.asked.request.request == request; });
    }
    // Whether one of this match is not over: one left from another has nobody here to answer it.
    [[nodiscard]] bool WaitingOf(const std::uint64_t match) const {
        const std::lock_guard<std::mutex> lock(lock_);
        return std::ranges::any_of(entries_, [&](const Entry& entry) { return entry.asked.match == match; });
    }
    // Those, oldest first (for the pages: what waits).
    [[nodiscard]] std::vector<StashAsked> All() const {
        const std::lock_guard<std::mutex> lock(lock_);
        std::vector<StashAsked> all;
        for (const Entry& entry : entries_) all.push_back(entry.asked);
        return all;
    }
    // What came of those answered, each once.
    [[nodiscard]] std::vector<StashAnswer> TakeAnswers() {
        const std::lock_guard<std::mutex> lock(lock_);
        std::vector<StashAnswer> answers;
        for (Entry& entry : entries_) {
            if (entry.stage == Stage::Answered) answers.push_back({std::move(entry.asked), std::move(entry.result)});
        }
        std::erase_if(entries_, [](const Entry& entry) { return entry.stage == Stage::Answered; });
        return answers;
    }

    // A World of this match (0: a Solo World) sends these now.
    [[nodiscard]] std::vector<world::ItemRequest> TakeToSend(const std::uint64_t match) {
        const std::lock_guard<std::mutex> lock(lock_);
        std::erase_if(entries_, [&](const Entry& entry) { return entry.stage == Stage::Again && entry.asked.match != match; });
        std::vector<world::ItemRequest> requests;
        for (Entry& entry : entries_) {
            if (entry.stage != Stage::Asked && entry.stage != Stage::Again) continue;
            entry.stage = Stage::Sent;
            requests.push_back(entry.asked.request);
        }
        return requests;
    }
    // What the authority said (a result of a request that is not here, or answered already: nothing).
    void Answer(std::vector<world::ItemRequestResult> results) {
        const std::lock_guard<std::mutex> lock(lock_);
        for (world::ItemRequestResult& result : results) {
            const auto entry = std::ranges::find_if(entries_, [&](const Entry& each) { return each.asked.request.request == result.request; });
            if (entry == entries_.end() || entry->stage == Stage::Answered) continue;
            entry->stage = Stage::Answered;
            entry->result = std::move(result);
        }
    }

    // Both Worlds go: what is over is taken, and with it what was never sent, given back as a refusal gives it back; what
    // was sent waits for the next Sim World.
    [[nodiscard]] std::vector<StashAnswer> TakeAsWorldsGo() {
        {
            const std::lock_guard<std::mutex> lock(lock_);
            for (Entry& entry : entries_) {
                if (entry.stage == Stage::Sent) entry.stage = Stage::Again;
                if (entry.stage != Stage::Asked) continue;
                entry.stage = Stage::Answered;
                entry.result = world::ItemRequestResult{.request = entry.asked.request.request, .refused = world::ItemRefusal::NoPlayer};
                if (entry.asked.request.op.kind == world::ItemOpKind::TakeOut) entry.result.back = entry.asked.request.brought;
            }
        }
        return TakeAnswers();
    }
    void Clear() {
        const std::lock_guard<std::mutex> lock(lock_);
        entries_.clear();
    }

private:
    enum class Stage : std::uint8_t { Asked, Sent, Again, Answered };
    struct Entry final {
        StashAsked asked;
        Stage stage = Stage::Asked;
        world::ItemRequestResult result{};
    };
    mutable std::mutex lock_;
    std::uint64_t next_ = FirstRequestNumber();
    std::vector<Entry> entries_;
};

} // namespace object_fps_pvp::client
