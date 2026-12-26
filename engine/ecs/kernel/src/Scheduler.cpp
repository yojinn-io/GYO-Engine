// Scheduler (spec D; target/kernel DI-KS 3 and 5; target/scheduler.zh-Hant.md).
//
// Per schedule, at Finish only:
//   1. nodes: each mount of the schedule (a System step), each declared sync
//      point and each stage end (a sync point);
//   2. order edges: stage order (every node of a stage before its stage end,
//      the stage end before every node of the next stage), before / after of
//      mounts and sets; a before / after against stage order is D-E5, a cycle
//      D-E6; a target the schedule does not have makes no edge and is listed
//      (FrozenRegistry::UnresolvedOrders): Systems in registrationSeq order,
//      then sets in registration order;
//   3. conflict edges, kept apart from order edges (DI-KS 5): within a stage,
//      a pair conflicts when one writes what the other reads or writes, either
//      holds ExclusiveWorld, both declare one effect, or both defer a write of
//      one component (spec D.1 conditions 1 to 4);
//   4. a conflicting pair with no order path gets an edge from the lower
//      registrationSeq to the higher and is listed as a tie (spec D.2 step 10):
//      there is no ambiguity error
//      (v8-arch-gyo2-no-ambiguity-detection). Pairs are taken in (seq, seq)
//      order and the reachability is updated after each added edge, so the
//      result is fixed and acyclic;
//   5. the Plan: Kahn's algorithm taking, among ready nodes, the System with
//      the lowest registrationSeq; a sync point only when no
//      System is ready (spec D.2 step 12). The tie key is registrationSeq
//      alone: no name, no address, no hash (spec D-10);
//   6. the resolved order (FrozenRegistry::OrderGraph): every order edge,
//      tie edges included, with sync points and stage ends expanded
//      so each edge is System to System, labelled with its source.
// Removed Systems (tombstones) are not nodes. Built again at every BuildPlans.
// No hash containers anywhere (DI-KS 3); maps are ordered.

#include "engine/kernel/detail/RegistryData.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace GYO::Kernel::Detail {
namespace {

class BitRows {
public:
    explicit BitRows(std::size_t n) : n_(n), words_((n + 63) / 64), bits_(n * words_, 0) {}
    [[nodiscard]] bool Test(std::size_t row, std::size_t column) const {
        return ((bits_[row * words_ + column / 64] >> (column % 64)) & 1U) != 0;
    }
    void Set(std::size_t row, std::size_t column) { bits_[row * words_ + column / 64] |= std::uint64_t{1} << (column % 64); }
    void OrRow(std::size_t into, std::size_t from) {
        for (std::size_t w = 0; w < words_; ++w) bits_[into * words_ + w] |= bits_[from * words_ + w];
    }
    [[nodiscard]] std::size_t Size() const noexcept { return n_; }

private:
    std::size_t n_;
    std::size_t words_;
    std::vector<std::uint64_t> bits_;
};

struct Node {
    StepKind kind;
    std::size_t stage;
    // System: index into data.systems (== registrationSeq) and its mount.
    std::uint32_t system = 0;
    std::size_t mount = 0;
    std::string name;
};

template <class T>
bool Intersects(const std::vector<T>& a, const std::vector<T>& b, T* found) {
    auto i = a.begin();
    auto j = b.begin();
    while (i != a.end() && j != b.end()) {
        if (*i < *j) {
            ++i;
        } else if (*j < *i) {
            ++j;
        } else {
            if (found != nullptr) *found = *i;
            return true;
        }
    }
    return false;
}

std::string KeyName(const RegistryData& data, const AccessKey& key) {
    switch (key.kind) {
    case AccessKind::Component: return "component '" + data.components[key.id].name + "'";
    case AccessKind::Resource: return "resource '" + data.resources[key.id].name + "'";
    case AccessKind::Message: return "message '" + data.messages[key.id].name + "'";
    }
    return "?";
}

// Spec D.1 conditions 1 to 4. Returns what the pair conflicts on, or "".
std::string ConflictBetween(const RegistryData& data, const SystemRecord& a, const SystemRecord& b) {
    if (a.access.exclusive || b.access.exclusive) return "ExclusiveWorld";
    AccessKey key{};
    std::vector<AccessKey> touchedB = b.access.writes;
    touchedB.insert(touchedB.end(), b.access.reads.begin(), b.access.reads.end());
    std::sort(touchedB.begin(), touchedB.end());
    if (Intersects(a.access.writes, touchedB, &key)) return KeyName(data, key);
    std::vector<AccessKey> touchedA = a.access.writes;
    touchedA.insert(touchedA.end(), a.access.reads.begin(), a.access.reads.end());
    std::sort(touchedA.begin(), touchedA.end());
    if (Intersects(b.access.writes, touchedA, &key)) return KeyName(data, key);
    EffectId effect = 0;
    if (Intersects(a.effects, b.effects, &effect)) return "effect '" + data.effects[effect].name + "'";
    ComponentId component = 0;
    if (Intersects(a.access.deferredWrites, b.access.deferredWrites, &component)) {
        return "deferred writes of component '" + data.components[component].name + "'";
    }
    return {};
}

class ScheduleBuilder {
public:
    ScheduleBuilder(RegistryData& data, const ScheduleRecord& record) : data_(data), s_(record.options) {}

    void Build() {
        MakeNodes();
        direct_ = std::make_unique<BitRows>(nodes_.size());
        succ_.assign(nodes_.size(), {});
        StageEdges();
        // Errors are collected, not returned on (spec D.2, D-5): a D-E5 order, like an
        // unresolved one, leaves out one edge and the analysis goes on; only a cycle stops it (no order
        // to analyse). The Plan is built only when this schedule had no error.
        DeclaredEdges();
        if (data_.schedulerShuffle != 0) {
            for (auto& list : succ_) {
                if (!list.empty()) std::rotate(list.begin(), list.begin() + data_.schedulerShuffle % list.size(), list.end());
            }
        }
        std::vector<std::size_t> order;
        if (!TopologicalOrder(order)) return;
        Closure(order);
        Conflicts();
        if (failed_) return;
        MakePlan();
    }

private:
    void Error(StartupCode code, std::string rule, std::string message, std::vector<std::string> subjects,
               std::vector<std::string> sources = {}) {
        data_.Error(code, std::move(rule), std::move(message), std::move(subjects), std::move(sources));
        failed_ = true;
    }

    const SystemRecord& SystemOf(std::size_t node) const { return data_.systems[nodes_[node].system]; }
    bool IsSystem(std::size_t node) const { return nodes_[node].kind == StepKind::System; }

    void MakeNodes() {
        for (std::size_t stage = 0; stage < s_.stages.size(); ++stage) {
            const std::string& stageName = s_.stages[stage];
            for (std::size_t i = 0; i < data_.systems.size(); ++i) {
                const SystemRecord& system =
                    data_.systems[data_.schedulerShuffle != 0 ? data_.systems.size() - 1 - i : i];
                if (system.removed) continue;
                for (std::size_t m = 0; m < system.options.mounts.size(); ++m) {
                    const Mount& mount = system.options.mounts[m];
                    if (mount.schedule != s_.name || mount.stage != stageName) continue;
                    if (mounted_.count(system.seq) != 0) continue;  // D-E19, reported by Registry.cpp
                    mounted_[system.seq] = nodes_.size();
                    nodes_.push_back(Node{StepKind::System, stage, system.seq, m, system.options.name});
                }
            }
            for (const SyncPointOptions& sync : s_.syncPoints) {
                if (sync.stage != stageName) continue;
                syncNodes_[sync.name] = nodes_.size();
                nodes_.push_back(Node{StepKind::SyncPoint, stage, 0, 0, sync.name});
            }
            stageEnd_.push_back(nodes_.size());
            syncNodes_[stageName] = nodes_.size();
            nodes_.push_back(Node{StepKind::SyncPoint, stage, 0, 0, stageName});
        }
    }

    // source: what the edge comes from (OrderGraph); the first one added is kept.
    void AddEdge(std::size_t from, std::size_t to, OrderSource source = OrderSource::Stage) {
        if (direct_->Test(from, to)) return;
        direct_->Set(from, to);
        succ_[from].push_back(to);
        edgeSource_.emplace(std::make_pair(from, to), source);
    }

    void StageEdges() {
        for (std::size_t node = 0; node < nodes_.size(); ++node) {
            const std::size_t stage = nodes_[node].stage;
            if (node == stageEnd_[stage]) continue;
            AddEdge(node, stageEnd_[stage]);
            if (stage > 0) AddEdge(stageEnd_[stage - 1], node);
        }
        for (std::size_t stage = 1; stage < stageEnd_.size(); ++stage) {
            AddEdge(stageEnd_[stage - 1], stageEnd_[stage]);
        }
    }

    // Nodes a before / after target stands for. A set label: every member of a set this schedule declares (none for
    // a set with no members). Any other label: a System mounted here, or a sync point (not by a stage's name).
    // Nullopt: the schedule has no such target.
    std::optional<std::vector<std::size_t>> Resolve(const OrderTarget& target) const {
        const std::string& name = target.Name();
        if (target.IsSet()) {
            if (const auto set = setMembers_.find(name); set != setMembers_.end()) return set->second;
            return std::nullopt;
        }
        if (const auto system = systemByName_.find(name); system != systemByName_.end()) {
            return std::vector<std::size_t>{system->second};
        }
        if (const auto sync = syncNodes_.find(name);
            sync != syncNodes_.end() && std::find(s_.stages.begin(), s_.stages.end(), name) == s_.stages.end()) {
            return std::vector<std::size_t>{sync->second};
        }
        return std::nullopt;
    }

    void Order(std::size_t from, std::size_t to, const std::string& subject, const std::string& source) {
        if (from == to) {
            Error(StartupCode::DE6, "D.2", subject + " is ordered before itself in schedule '" + s_.name + "'",
                  {nodes_[from].name}, {source});
            return;
        }
        const std::size_t sf = nodes_[from].stage;
        const std::size_t st = nodes_[to].stage;
        if (sf > st) {
            Error(StartupCode::DE5, "D.2",
                  "'" + nodes_[from].name + "' (stage " + s_.stages[sf] + ") is ordered before '" + nodes_[to].name +
                      "' (stage " + s_.stages[st] + ") in schedule '" + s_.name + "', against stage order",
                  {nodes_[from].name, nodes_[to].name}, {source});
            return;
        }
        if (sf == st) AddEdge(from, to, OrderSource::Declared);
    }

    // Who declares an order: a System (with where it was registered) or a set.
    struct Subject {
        const std::string& name;
        bool isSet;
        std::string source;

        [[nodiscard]] std::string Text() const { return (isSet ? "set '" : "System '") + name + "'"; }
    };

    // An order or set membership whose target this schedule does not have: no
    // edge, listed for diagnosis (FrozenRegistry::UnresolvedOrders).
    void RecordUnresolved(const Subject& subject, OrderRelation relation, const OrderTarget& target) {
        data_.unresolvedOrders.push_back(UnresolvedOrder{.schedule = s_.name,
                                                         .subject = subject.name,
                                                         .subjectIsSet = subject.isSet,
                                                         .relation = relation,
                                                         .target = target.Name(),
                                                         .targetIsSet = target.IsSet()});
    }

    // Orders each of `nodes` (a System's node, or a set's members) before or after every node of each target; a target
    // the schedule does not have makes no edge and is recorded.
    void OrderAgainst(const std::vector<std::size_t>& nodes, const Subject& subject, const std::vector<OrderTarget>& targets,
                      OrderRelation relation) {
        const std::string text = subject.Text();
        for (const OrderTarget& target : targets) {
            const auto resolved = Resolve(target);
            if (!resolved) {
                RecordUnresolved(subject, relation, target);
                continue;
            }
            for (std::size_t node : nodes) {
                for (std::size_t to : *resolved) {
                    relation == OrderRelation::Before ? Order(node, to, text, subject.source)
                                                      : Order(to, node, text, subject.source);
                }
            }
        }
    }

    void DeclaredEdges() {
        for (const auto& [seq, node] : mounted_) systemByName_[data_.systems[seq].options.name] = node;
        // Only a declared set is a set. It is a target even with no members (it resolves to no node); joining a set
        // the schedule does not declare makes no member, so an order to that name is unresolved too.
        for (const SetRecord& set : data_.sets) {
            if (set.options.schedule == s_.name) setMembers_[set.options.name];
        }
        for (const auto& [seq, node] : mounted_) {
            const Mount& mount = data_.systems[seq].options.mounts[nodes_[node].mount];
            for (const SetTarget& set : mount.sets) {
                if (const auto members = setMembers_.find(set.Name()); members != setMembers_.end()) {
                    members->second.push_back(node);
                }
            }
        }
        for (const auto& [seq, node] : mounted_) {
            const SystemRecord& system = data_.systems[seq];
            const Mount& mount = system.options.mounts[nodes_[node].mount];
            const Subject subject{.name = system.options.name, .isSet = false, .source = SourceText(system.source)};
            for (const SetTarget& set : mount.sets) {
                if (setMembers_.count(set.Name()) == 0) RecordUnresolved(subject, OrderRelation::InSet, set);
            }
            OrderAgainst({node}, subject, mount.before, OrderRelation::Before);
            OrderAgainst({node}, subject, mount.after, OrderRelation::After);
        }
        for (const SetRecord& set : data_.sets) {
            if (set.options.schedule != s_.name) continue;
            const std::vector<std::size_t>& members = setMembers_.at(set.options.name);
            const Subject subject{.name = set.options.name, .isSet = true, .source = {}};
            OrderAgainst(members, subject, set.options.before, OrderRelation::Before);
            OrderAgainst(members, subject, set.options.after, OrderRelation::After);
        }
    }

    bool TopologicalOrder(std::vector<std::size_t>& order) {
        std::vector<std::size_t> indegree(nodes_.size(), 0);
        for (const auto& list : succ_) for (std::size_t to : list) ++indegree[to];
        std::set<std::size_t> ready;
        for (std::size_t node = 0; node < nodes_.size(); ++node) if (indegree[node] == 0) ready.insert(node);
        while (!ready.empty()) {
            const std::size_t node = *ready.begin();
            ready.erase(ready.begin());
            order.push_back(node);
            for (std::size_t to : succ_[node]) if (--indegree[to] == 0) ready.insert(to);
        }
        if (order.size() == nodes_.size()) return true;
        // Report one cycle among the remaining nodes. A node Kahn could not take
        // has an untaken predecessor, so walking untaken predecessors from the
        // lowest untaken node must repeat a node: that segment is a cycle (found
        // backwards, reported forwards). Walking successors instead can leave the
        // cycle downstream of it and run off the graph.
        std::vector<bool> taken(nodes_.size(), false);
        for (std::size_t node : order) taken[node] = true;
        std::vector<std::vector<std::size_t>> pred(nodes_.size());
        for (std::size_t from = 0; from < nodes_.size(); ++from) {
            for (std::size_t to : succ_[from]) pred[to].push_back(from);
        }
        std::size_t start = 0;
        while (taken[start]) ++start;
        std::vector<std::size_t> path;
        std::vector<std::size_t> seenAt(nodes_.size(), kNone);
        std::size_t current = start;
        while (seenAt[current] == kNone) {
            seenAt[current] = path.size();
            path.push_back(current);
            std::size_t next = kNone;
            for (std::size_t from : pred[current]) {
                if (!taken[from] && (next == kNone || from < next)) next = from;
            }
            GYO_ASSERT(next != kNone);
            current = next;
        }
        path.erase(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(seenAt[current]));
        std::reverse(path.begin(), path.end());
        path.push_back(path.front());
        std::vector<std::string> cycle;
        std::string text;
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            cycle.push_back(nodes_[path[i]].name);
            text += nodes_[path[i]].name + " -> ";
        }
        text += nodes_[path.back()].name;
        Error(StartupCode::DE6, "D.2", "order cycle in schedule '" + s_.name + "': " + text, cycle);
        return false;
    }

    void Closure(const std::vector<std::size_t>& order) {
        reach_ = std::make_unique<BitRows>(nodes_.size());
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            for (std::size_t to : succ_[*it]) {
                reach_->Set(*it, to);
                reach_->OrRow(*it, to);
            }
        }
    }

    void AddTieEdge(std::size_t first, std::size_t second) {
        AddEdge(first, second, OrderSource::TieBreak);
        for (std::size_t x = 0; x < nodes_.size(); ++x) {
            if (x == first || reach_->Test(x, first)) {
                reach_->Set(x, second);
                reach_->OrRow(x, second);
            }
        }
    }

    void Conflicts() {
        for (std::size_t stage = 0; stage < s_.stages.size(); ++stage) {
            std::vector<std::size_t> members;
            for (std::size_t node = 0; node < nodes_.size(); ++node) {
                if (IsSystem(node) && nodes_[node].stage == stage) members.push_back(node);
            }
            std::sort(members.begin(), members.end(),
                      [&](std::size_t a, std::size_t b) { return nodes_[a].system < nodes_[b].system; });
            for (std::size_t i = 0; i < members.size(); ++i) {
                for (std::size_t j = i + 1; j < members.size(); ++j) {
                    const std::size_t a = members[i];
                    const std::size_t b = members[j];
                    const SystemRecord& sa = SystemOf(a);
                    const SystemRecord& sb = SystemOf(b);
                    const std::string on = ConflictBetween(data_, sa, sb);
                    if (on.empty()) continue;
                    conflicts_.emplace_back(a, b);
                    if (reach_->Test(a, b) || reach_->Test(b, a)) continue;  // data conflict, ordered
                    AddTieEdge(a, b);
                    data_.ties.push_back(TieBreak{s_.name, sa.options.name, sb.options.name});
                }
            }
        }
    }

    void MakePlan() {
        std::vector<std::size_t> indegree(nodes_.size(), 0);
        for (const auto& list : succ_) for (std::size_t to : list) ++indegree[to];
        // Key: (0, registrationSeq) for a System, (1, node) for a sync point.
        std::set<std::pair<int, std::size_t>> ready;
        const auto key = [&](std::size_t node) {
            return IsSystem(node) ? std::make_pair(0, static_cast<std::size_t>(nodes_[node].system)) : std::make_pair(1, node);
        };
        std::map<std::pair<int, std::size_t>, std::size_t> nodeOf;
        for (std::size_t node = 0; node < nodes_.size(); ++node) {
            nodeOf[key(node)] = node;
            if (indegree[node] == 0) ready.insert(key(node));
        }
        Plan plan;
        plan.schedule = s_.name;
        plan.hookRoundLimit = s_.hookRoundLimit;
        std::vector<std::size_t> position(nodes_.size(), 0);
        while (!ready.empty()) {
            const std::size_t node = nodeOf[*ready.begin()];
            ready.erase(ready.begin());
            position[node] = plan.steps.size();
            plan.steps.push_back(Step{nodes_[node].kind, IsSystem(node) ? nodes_[node].system : 0U, nodes_[node].name});
            for (std::size_t to : succ_[node]) if (--indegree[to] == 0) ready.insert(key(to));
        }
        GYO_ASSERT(plan.steps.size() == nodes_.size());
        // Spec D-2: every conflict edge has a fixed order in the Plan.
        for (const auto& [a, b] : conflicts_) {
            GYO_ASSERT(reach_->Test(a, b) ? position[a] < position[b] : position[b] < position[a]);
        }
        data_.plans.push_back(std::move(plan));
        MakeOrder();
    }

    // FrozenRegistry::OrderGraph: from each System, the Systems reached by one
    // direct edge or through non-System nodes only. A direct edge keeps its own
    // source (Declared or TieBreak); a path through other nodes is SyncPoint
    // when one of its edges is declared (a before / after to or from a named
    // sync point: the only declared edges that reach a non-System node), Stage
    // otherwise. A pair reached both ways is listed with each source.
    void MakeOrder() {
        std::set<std::tuple<RegistrationSeq, RegistrationSeq, OrderSource>> edges;
        for (std::size_t from = 0; from < nodes_.size(); ++from) {
            if (!IsSystem(from)) continue;
            const RegistrationSeq first = nodes_[from].system;
            // (node, through a declared edge or named sync point) pairs to walk.
            std::vector<std::pair<std::size_t, bool>> pending;
            std::set<std::pair<std::size_t, bool>> seen;
            for (std::size_t to : succ_[from]) {
                const OrderSource source = edgeSource_.at(std::make_pair(from, to));
                if (IsSystem(to)) {
                    edges.emplace(first, nodes_[to].system, source);
                    continue;
                }
                const std::pair<std::size_t, bool> state{to, source != OrderSource::Stage};
                if (seen.insert(state).second) pending.push_back(state);
            }
            while (!pending.empty()) {
                const auto [node, declared] = pending.back();
                pending.pop_back();
                for (std::size_t to : succ_[node]) {
                    const bool through = declared || edgeSource_.at(std::make_pair(node, to)) != OrderSource::Stage;
                    if (IsSystem(to)) {
                        edges.emplace(first, nodes_[to].system, through ? OrderSource::SyncPoint : OrderSource::Stage);
                        continue;
                    }
                    const std::pair<std::size_t, bool> state{to, through};
                    if (seen.insert(state).second) pending.push_back(state);
                }
            }
        }
        ScheduleOrder order{s_.name, {}};
        for (const auto& [first, second, source] : edges) {
            order.edges.push_back(OrderEdge{data_.systems[first].options.name, data_.systems[second].options.name, source});
        }
        data_.orders.push_back(std::move(order));
    }

    static constexpr std::size_t kNone = ~std::size_t{0};

    RegistryData& data_;
    const ScheduleOptions& s_;
    std::vector<Node> nodes_;
    std::vector<std::size_t> stageEnd_;
    std::map<std::string, std::size_t> syncNodes_;
    std::map<RegistrationSeq, std::size_t> mounted_;
    std::map<std::string, std::size_t> systemByName_;
    std::map<std::string, std::vector<std::size_t>> setMembers_;
    std::unique_ptr<BitRows> direct_;
    std::unique_ptr<BitRows> reach_;
    std::vector<std::vector<std::size_t>> succ_;
    std::map<std::pair<std::size_t, std::size_t>, OrderSource> edgeSource_;
    std::vector<std::pair<std::size_t, std::size_t>> conflicts_;
    bool failed_ = false;
};

} // namespace

void BuildPlans(RegistryData& data) {
    for (const ScheduleRecord& record : data.schedules) {
        ScheduleBuilder builder(data, record);
        builder.Build();
    }
}

} // namespace GYO::Kernel::Detail
