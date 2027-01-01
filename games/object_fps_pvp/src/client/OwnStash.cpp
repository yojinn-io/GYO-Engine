#include "client/OwnStash.hpp"

#include "client/GameEnd.hpp"
#include "client/GameOrigin.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/client/Trade.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;
namespace WT = GYO::Engine::WorldTime;

using present::UiLine;

namespace {

// What came back of a request into the stash (AddToStash). What joined no stack is at the end; of a TakeOut's, it goes
// where its item was. An offer that was not given was not taken.
void PutBack(PlayerSave& save, const PW::ItemTables& tables, const StashAnswer& answer) {
    if (answer.result.refused && answer.asked.take) UncountTake(save, *answer.asked.take);
    const std::size_t end = save.stash.size();
    for (const PW::CarriedItem& item : answer.result.back) AddToStash(save, tables, item);
    if (answer.asked.request.op.kind != PW::ItemOpKind::TakeOut || answer.asked.place >= end) return;
    std::rotate(save.stash.begin() + static_cast<std::ptrdiff_t>(answer.asked.place), save.stash.begin() + static_cast<std::ptrdiff_t>(end), save.stash.end());
}
// The items that came back for a quest delivered, or put away when it cannot be any more: what was given is judged anew, as
// the file may have been changed from outside meanwhile.
DeliveryEnd TakeDelivery(PlayerSave& save, const PW::ItemTables& tables, const QuestContent* quests, const StashAnswer& answer) {
    const Quest* quest = quests != nullptr ? quests->Find(answer.asked.delivery->quest) : nullptr;
    if (quest != nullptr && !DeliverQuest(save, tables, *quest, answer.result.back, answer.asked.delivery->stashed)) return DeliveryEnd::Delivered;
    PutBack(save, tables, answer);
    return DeliveryEnd::PutAway;
}
// Whether any of them changes the save (PutBack, TakeDelivery).
bool ChangeTheSave(const std::vector<StashAnswer>& answers) {
    return std::ranges::any_of(answers, [](const StashAnswer& answer) { return !answer.result.back.empty() || (answer.result.refused && answer.asked.take); });
}

StashAsked AskedOf(const ClientView& view, const PW::ItemOp& op) {
    return StashAsked{.request = {.op = op, .world = view.generation.value_or(0)}, .match = view.matchId};
}

StashAsked GiveAsked(const ClientView& view, std::vector<PW::CarriedItem> items, std::vector<PW::ItemPart> parts) {
    StashAsked asked = AskedOf(view, {.kind = PW::ItemOpKind::Give});
    asked.request.brought = std::move(items);
    asked.request.parts = std::move(parts);
    return asked;
}

K::SystemResult WriteOwnSave(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<ScreenRequest> request, K::Query<K::Read<PW::PlayerCombat>> combats,
                             K::ResMut<OwnStash> own) {
    if (!own.Read().writeAsked) return {};
    const PW::PlayerCombat* combat = sim->ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(sim->ownPlayer) : nullptr;
    const bool alive = combat != nullptr && combat->life == sim::LifeState::Alive;
    const bool writes = own.Read().inMemory && own.Read().read && origin->takesCarried && alive && !sim->roundOver && !request->next;
    if (writes && own.Read().requests->Waiting()) return {};
    own->writeAsked = false;
    if (!writes) return {};
    const auto written = RewriteSave(own.Read().path, [&](PlayerSave& save) {
        PutOwnInto(*own, save);
        save.body.items = sim->carried;
    });
    if (!written) LogSaveFailure("the stash and what is carried", written.error());
    return {};
}

// Main/Last. Not a game that goes on (the Match's next leg; ResumeMatch, whose attempt asks again), nor a connection that
// ended or a Match that moved on, where no answer comes to this World any more.
K::SystemResult WaitForStash(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<WT::RealTime> real, K::Res<LeaveState> leave, K::ResMut<OwnStash> own,
                             K::ResMut<ScreenRequest> request) {
    const std::optional<ScreenChange>& next = request.Read().next;
    const bool leaves = origin->screen == Screen::MultiGame && next && next->screen != Screen::MultiGame && next->screen != Screen::ResumeMatch;
    bool waits = leaves && !sim->ended && !sim->movedTo && own.Read().requests->WaitingOf(sim->matchId);
    if (waits) {
        if (!own.Read().waitingSince) own->waitingSince = leave->started ? leave->firstSent : real->elapsed;
        waits = real->elapsed - *own.Read().waitingSince < static_cast<WT::Nanoseconds>(origin->reconnect.leaveWait * 1e9);
    }
    if (request.Read().waitsForStash != waits) request->waitsForStash = waits;
    return {};
}

} // namespace

Base::Result<void, SaveFailure> ChangeOwn(OwnStash& own, const std::function<bool(PlayerSave&)>& change) {
    if (own.inMemory) {
        change(own.save);
        return {};
    }
    auto changed = RewriteSaveIf(own.path, change);
    if (!changed) return Base::Err(std::move(changed).error());
    own.save = std::move(*changed);
    own.read = true;
    return {};
}

Base::Result<void, SaveFailure> ReadOwn(OwnStash& own) {
    return ChangeOwn(own, [](PlayerSave&) { return false; });
}

void PutOwnInto(const OwnStash& own, PlayerSave& save) {
    if (!own.read) return;
    save.stash = own.save.stash;
    save.quests = own.save.quests;
    save.merchants = own.save.merchants;
}

void AskOwnSave(OwnStash& own) { own.writeAsked = own.inMemory; }

std::vector<StashRow> RowsOf(const OwnStash& own) {
    std::vector<StashRow> rows;
    for (std::size_t place = 0; place < own.save.stash.size(); ++place) rows.push_back({own.save.stash[place], place});
    std::vector<StashAsked> out = own.requests->All();
    std::erase_if(out, [](const StashAsked& asked) { return asked.request.op.kind != PW::ItemOpKind::TakeOut; });
    std::ranges::stable_sort(out, {}, &StashAsked::place);
    for (const StashAsked& asked : out) {
        const PW::CarriedItem& item = asked.request.brought.front();
        rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(std::min(asked.place, rows.size())), StashRow{{item.item, item.rounds, item.count, item.contents}, std::nullopt});
    }
    return rows;
}

std::optional<AskedDelivery> WaitingDelivery(const OwnStash& own) {
    for (StashAsked& asked : own.requests->All()) {
        if (asked.delivery) return std::move(asked.delivery);
    }
    return std::nullopt;
}

std::string AskTakeOut(OwnStash& own, const ClientView& view, const present::UiLines& lines, const std::size_t place, const std::string_view shown,
                       const K::EntityId holder, const std::uint32_t slot) {
    if (WaitingDelivery(own)) return present::Tell(lines, UiLine::StashUnsettled);
    StashAsked asked = AskedOf(view, {.kind = PW::ItemOpKind::TakeOut, .holder = holder, .slot = slot});
    asked.place = place;
    std::optional<UiLine> refused;
    // Out of the stash first, and only then asked: a game that stops between the two has lost it, not doubled it.
    const auto taken = ChangeOwn(own, [&](PlayerSave& save) {
        if (Unsettled(save)) {
            refused = UiLine::StashUnsettled;
        } else if (place >= save.stash.size() || save.stash[place].item != shown) {
            refused = UiLine::StashNoEntry;
        }
        if (refused) return false;
        StashedItem& item = save.stash[place];
        asked.request.brought.push_back({std::move(item.item), {}, item.rounds, item.count, std::move(item.contents)});
        save.stash.erase(save.stash.begin() + static_cast<std::ptrdiff_t>(place));
        return true;
    });
    if (!taken) return SaveText(lines, taken.error());
    if (refused) return present::Tell(lines, *refused);
    own.requests->Ask(std::move(asked));
    return {};
}

std::string AskPutAway(OwnStash& own, const ClientView& view, const present::UiLines& lines, const K::EntityId item) {
    return AskPutAway(own, view, lines, std::vector<PW::ItemPart>{{item, 0}}, std::nullopt);
}

std::string AskPutAway(OwnStash& own, const ClientView& view, const present::UiLines& lines, std::vector<PW::ItemPart> parts,
                       std::optional<AskedDelivery> delivery) {
    if (const auto now = ReadOwn(own); !now) return SaveText(lines, now.error());
    // Until the Match's receipt is in the save, the save has the item as well; a stash that was never read is not written.
    if (!own.read || Unsettled(own.save)) return present::Tell(lines, UiLine::StashUnsettled);
    StashAsked asked = AskedOf(view, {.kind = PW::ItemOpKind::PutAway});
    asked.request.parts = std::move(parts);
    asked.delivery = std::move(delivery);
    own.requests->Ask(std::move(asked));
    return {};
}

std::uint64_t AskGive(OwnStash& own, const ClientView& view, std::vector<PW::CarriedItem> items, std::vector<PW::ItemPart> parts) {
    return own.requests->Ask(GiveAsked(view, std::move(items), std::move(parts)));
}

std::variant<std::uint64_t, std::string> AskLimited(OwnStash& own, const ClientView& view, const present::UiLines& lines, std::vector<PW::CarriedItem> items,
                                                    std::vector<PW::ItemPart> parts, const Merchant& merchant, const MerchantOffer& offer) {
    GYO_ASSERT(offer.limit && "an offer without a limit is not counted: AskGive asks for it");
    StashAsked asked = GiveAsked(view, std::move(items), std::move(parts));
    std::optional<UiLine> refused;
    const auto counted = ChangeOwn(own, [&](PlayerSave& save) {
        // A single player's that was not read as the game began is not the player's, and is never written.
        if ((own.inMemory && !own.read) || Unsettled(save)) {
            refused = UiLine::StashUnsettled;
            return false;
        }
        asked.take = LimitedTake{merchant.id, offer.id, TripOf(save, view.generation)};
        // By the save as it is now: what the shop was shown by may be older, or not have been read.
        if (AtLimit(offer, TimesTaken(save, *asked.take))) {
            refused = UiLine::MerchantTaken;
            return false;
        }
        CountTake(save, *asked.take);
        return true;
    });
    if (!counted) return SaveText(lines, counted.error());
    if (refused) return present::Tell(lines, *refused);
    return own.requests->Ask(std::move(asked));
}

void BuildOwnStash(O::WorldSetup& setup, StashRequests& requests, std::string path, const bool inMemory,
                   std::shared_ptr<const PW::QuestContent> quests) {
    K::Registrar& r = setup.Registrar();
    r.Resource<OwnStash>({.name = "object_fps_pvp.OwnStash"});
    r.AddSystem<&WriteOwnSave>(InUpdate(std::string(WriteOwnSaveSystem::kName)));
    K::SystemOptions wait;
    wait.name = "object_fps_pvp.WaitForStash";
    Mount(wait, O::DefaultSchedules::frame, O::DefaultSchedules::last);
    r.AddSystem<&WaitForStash>(std::move(wait));
    setup.Prepare([requests = &requests, path = std::move(path), inMemory, quests = std::move(quests)](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(OwnStash{.requests = requests, .path = path, .inMemory = inMemory, .quests = quests});
        return {};
    });
}

void TakeStashAnswers(K::World& world) {
    std::vector<StashAnswer> answers = world.Resource<OwnStash>()->requests->TakeAnswers();
    if (answers.empty() && world.Resource<OwnStash>()->answers.empty()) return;
    OwnStash& own = *world.ResourceMut<OwnStash>();
    if (ChangeTheSave(answers)) {
        const PW::ItemTables tables = ItemTablesOf(*world.Resource<GameOrigin>());
        const auto put = ChangeOwn(own, [&](PlayerSave& save) {
            for (StashAnswer& answer : answers) {
                if (!answer.asked.delivery) {
                    PutBack(save, tables, answer);
                } else if (!answer.result.back.empty()) {
                    answer.end = TakeDelivery(save, tables, own.quests.get(), answer);
                }
            }
            return true;
        });
        if (!put) {
            LogSaveFailure("what came back into the stash", put.error());
            for (StashAnswer& answer : answers) {
                // Also when the save did not even read: no end was decided then.
                if (answer.asked.delivery && !answer.result.back.empty()) answer.end = DeliveryEnd::NotWritten;
            }
        }
    }
    own.answers = std::move(answers);
}

void SettleStash(StashRequests& requests, const GameOrigin& origin) {
    const std::vector<StashAnswer> answers = requests.TakeAsWorldsGo();
    if (!ChangeTheSave(answers)) return;
    const auto put = RewriteSave(origin.savePath, [&](PlayerSave& save) {
        const PW::ItemTables tables = ItemTablesOf(origin);
        for (const StashAnswer& answer : answers) PutBack(save, tables, answer);
    });
    if (!put) LogSaveFailure("what came back into the stash", put.error());
}

} // namespace object_fps_pvp::client
