#include "engine/asset/AssetStore.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <map>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "AddedValues.hpp"
#include "HandleBody.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Sha256.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/path/Uri.hpp"

namespace GYO::Engine::Asset {
namespace Detail {

const AssetId& IdOf(const HandleBody& body) noexcept { return body.Id(); }

const AssetLoadFailure* RequestFailureOf(const HandleBody& body) noexcept { return body.Failure(); }

std::uint64_t LifeOf(const HandleBody& body) noexcept {
    const HandleBody::Strong* hold = body.Hold();
    return hold != nullptr ? hold->life : kNoLife;
}

namespace {

// An edge's target when it has none. Edges, jobs and the loader paths name catalog entries by their index in the
// catalog's table (an added value has no file, no settings and no references).
constexpr std::size_t kNoEntry = static_cast<std::size_t>(-1);

// What a loader and an Add say when another C++ type declared the type name (one rule, one message).
constexpr std::string_view kTypeNameTaken = "another C++ type declared this type name";

// The store's reader-writer lock. It records the thread that holds it
// exclusively, so taking it again on that thread (shared or exclusive) is a
// GYO_ASSERT instead of a deadlock (5.8, E0). Shared holders are not recorded.
class StoreLock final {
public:
    void Lock() {
        CheckNotHeldHere();
        mutex_.lock();
        owner_.store(std::this_thread::get_id(), std::memory_order_relaxed);
    }
    void Unlock() {
        owner_.store(std::thread::id{}, std::memory_order_relaxed);
        mutex_.unlock();
    }
    void LockShared() const {
        CheckNotHeldHere();
        mutex_.lock_shared();
    }
    void UnlockShared() const { mutex_.unlock_shared(); }

private:
    void CheckNotHeldHere() const {
        GYO_ASSERT(owner_.load(std::memory_order_relaxed) != std::this_thread::get_id() &&
                   "the asset store's lock is taken again on the thread that holds it");
    }

    mutable std::shared_mutex mutex_;
    std::atomic<std::thread::id> owner_{};
};

class WriteGuard final {
public:
    explicit WriteGuard(StoreLock& lock) : lock_(lock) { lock_.Lock(); }
    ~WriteGuard() { lock_.Unlock(); }
    WriteGuard(const WriteGuard&) = delete;
    WriteGuard& operator=(const WriteGuard&) = delete;

private:
    StoreLock& lock_;
};

class ReadGuard final {
public:
    explicit ReadGuard(const StoreLock& lock) : lock_(lock) { lock_.LockShared(); }
    ~ReadGuard() { lock_.UnlockShared(); }
    ReadGuard(const ReadGuard&) = delete;
    ReadGuard& operator=(const ReadGuard&) = delete;

private:
    const StoreLock& lock_;
};

// (type, format): what a loader is chosen by.
using Slot = std::pair<std::string, std::string>;

// How a request (or an edge) went (5.5's three branches; 5.8's counts).
enum class Branch : std::uint8_t {
    Hit,
    HitReloading,
    Revive,
    ReviveReloading,
    NewQueued,
    NewWaiting,
    NewNoLoader,
    NewBadSettings,
    NewNoExecutor,
};

// The kind an edge was counted as when it was added (5.17's counts).
enum class EdgeKind : std::uint8_t { Hit, Revive, NewQueued, NewWaiting, NewBadSettings, NewNoExecutor, Skipped, Failed };

struct Edge {
    AssetEdge view;
    std::size_t target = kNoEntry;
    EdgeKind kind = EdgeKind::Failed;
    // The hold of a Held edge.
    std::shared_ptr<const HandleBody> hold;
};

// What a job saw of its file before reading it (render-pipeline declaration 20: what a rescan compares).
struct FileStamp {
    std::int64_t modifiedNs = 0;
    std::uint64_t size = 0;

    [[nodiscard]] friend bool operator==(const FileStamp&, const FileStamp&) = default;
};

// The file's stamp through engine/io, or nothing when it is not a regular file that can be read (a throw while
// asking, too: the next comparison sees it as changed, at worst one reload more).
std::optional<FileStamp> StampOf(const std::string& nativePath) noexcept {
    try {
        auto uri = IO::FS::NativeFileUri(nativePath);
        if (!uri) return std::nullopt;
        IO::FS::NativeFileSystem files;
        auto info = files.Stat(*uri);
        if (!info || info->type != IO::FS::FileType::Regular) return std::nullopt;
        return FileStamp{info->mtimeNs, info->sizeBytes};
    } catch (...) {
        return std::nullopt;
    }
}

// Alive (5.5): an entry has an info only while the asset is alive.
struct Info {
    std::uint64_t life = kNoLife;
    // Which value of this life (AS-10 (b)): 1 once the first is published, one more per replacing reload.
    std::uint64_t revision = 0;
    // The attempt number of the last job queued for this info: only its result is published (a newer job, of a
    // reload or of a change seen while the first load was in flight, cancels an older one's).
    std::uint64_t jobAttempt = 0;
    std::optional<AssetLoadFailure> reloadFailure;
    std::uint64_t reloadAttempt = 0;
    // What the last job that read the file saw before reading (none when it could not stat it).
    std::optional<FileStamp> stamp;
    bool stamped = false;
    std::weak_ptr<const HandleBody> body;
    std::uint32_t dropsToSkip = 0;
    AssetState state = AssetState::Queued;
    std::shared_ptr<const void> value;
    std::optional<std::type_index> valueType;
    std::optional<AssetLoadFailure> failure;
    std::optional<std::string> sourceDigest;
    std::vector<Edge> edges;
};

// A catalog entry: one per id for the store's whole life.
struct Entry {
    CatalogEntry catalog;
    Slot slot;
    // The life of the info, or of the next one.
    std::uint64_t life = kFirstLife;
    // Jobs queued for this id, across lives.
    std::uint64_t attempts = 0;
    // What the registered loader made of "settings" (5.3 (B) 2).
    std::shared_ptr<const void> settings;
    std::optional<AssetLoadFailure> badSettings;
    std::unique_ptr<Info> info;
};

// A job reads an info's first value (Load: Queued, then Loading) or replaces a Loaded info's value (Reload: the info
// stays Loaded).
enum class JobKind : std::uint8_t { Load, Reload };

// attempt is the entry's count of jobs queued, never reset (not even by a new life): only the info's last job matches
// it, so an older job of this life and any job of an earlier life are both told apart by it alone.
struct Job {
    std::size_t entry;
    std::uint64_t attempt = 0;
    JobKind kind = JobKind::Load;
};

struct Judgment {
    AssetState state;
    std::optional<AssetLoadFailure> failure;
};

// What a started job needs, copied under the lock.
struct Started {
    AssetId id;
    std::string path;
    // A reload's: what the last read of the file saw (a reload of a file that has not changed reads nothing).
    std::optional<std::optional<FileStamp>> lastRead;
    std::size_t maxBytes = 0;
    std::shared_ptr<const ErasedLoader> loader;
    std::shared_ptr<const void> settings;
};

struct Outcome {
    // A reload whose file has the stamp its last read saw: nothing read, nothing to publish.
    bool unchanged = false;
    std::optional<FileStamp> stamp;
    std::shared_ptr<const void> value;
    std::optional<std::type_index> valueType;
    std::optional<AssetLoadFailure> failure;
    std::optional<std::string> sourceDigest;
    std::vector<DeclaredReference> references;
};

struct ParsedEntry {
    std::size_t entry;
    ParsedSettings result;
};

// What is released after the lock: removed infos (their values and holds),
// values of cancelled jobs, holds of edges marked cyclic.
struct Garbage {
    std::vector<std::unique_ptr<Info>> infos;
    std::vector<std::shared_ptr<const void>> values;
    std::vector<std::shared_ptr<const HandleBody>> holds;
};

AssetLoadFailure NoLoaderFailure(const Entry& entry) {
    return AssetLoadFailure::Make(AssetLoadFailureCode::NoLoader, "no loader for the entry's type and format",
                                  entry.catalog.id.Text() + " (" + entry.slot.first + ", " + entry.slot.second + ")");
}

AssetLoadFailureCode FromReference(const ReferenceFailureCode code) {
    switch (code) {
    case ReferenceFailureCode::BadReference: return AssetLoadFailureCode::BadReference;
    case ReferenceFailureCode::UnlistedReference: return AssetLoadFailureCode::UnlistedReference;
    case ReferenceFailureCode::AmbiguousReference: return AssetLoadFailureCode::AmbiguousReference;
    }
    GYO_UNREACHABLE();
}

AssetLoadFailureCode FromFileRead(const FileReadFailureCode code) {
    switch (code) {
    case FileReadFailureCode::NotFound: return AssetLoadFailureCode::NotFound;
    case FileReadFailureCode::ReadFailed: return AssetLoadFailureCode::ReadFailed;
    case FileReadFailureCode::TooLarge: return AssetLoadFailureCode::TooLarge;
    }
    GYO_UNREACHABLE();
}

// The content root made absolute against the current directory once, when the
// store is made, so jobs on any thread name the same files whatever the
// current directory is later. A root the OS cannot make absolute is kept as
// given (reading under it fails with the file's own error).
AssetStoreOptions WithAbsoluteRoot(AssetStoreOptions options) {
    if (options.contentRoot.empty()) return options;
    auto uri = IO::FS::NativeFileUri(options.contentRoot);
    if (!uri) return options;
    auto absolute = IO::Path::NativePathFromFileUri(*uri);
    if (absolute) options.contentRoot = std::move(*absolute);
    return options;
}

// Counts a started job down when it leaves Run, however it leaves.
class RunningJob final {
public:
    RunningJob(std::atomic<std::size_t>& running, std::mutex& mutex, std::condition_variable& done)
        : running_(running), mutex_(mutex), done_(done) {}
    ~RunningJob() {
        {
            const std::lock_guard guard(mutex_);
            running_.fetch_sub(1);
        }
        done_.notify_all();
    }
    RunningJob(const RunningJob&) = delete;
    RunningJob& operator=(const RunningJob&) = delete;

private:
    std::atomic<std::size_t>& running_;
    std::mutex& mutex_;
    std::condition_variable& done_;
};

} // namespace

class StoreState final : public ContentPathIndex, public std::enable_shared_from_this<StoreState> {
public:
    StoreState(const std::span<const CatalogEntry> entries, AssetStoreOptions options, AssetExecutor* executor)
        : options_(WithAbsoluteRoot(std::move(options))), executor_(executor), drops_(std::make_shared<DropQueue>()) {
        entries_.reserve(entries.size());
        for (const CatalogEntry& catalog : entries) {
            GYO_ASSERT(!IsAddedAssetId(catalog.id.Text()) &&
                       "a catalog entry's id is in the form the store gives added values");
            const bool added = byId_.emplace(catalog.id, entries_.size()).second;
            GYO_ASSERT(added && "the store's catalog entries have one id twice");
            byPath_[catalog.path].push_back(catalog.id);
            Entry entry;
            entry.catalog = catalog;
            entry.slot = Slot{catalog.type, EffectiveFormat(catalog)};
            entries_.push_back(std::move(entry));
        }
    }

    [[nodiscard]] std::span<const AssetId> IdsAt(const std::string_view path) const override {
        const auto found = byPath_.find(std::string(path));
        if (found == byPath_.end()) return {};
        return found->second;
    }

    // ---- Requests (5.5) ----

    std::shared_ptr<const HandleBody> Request(const AssetId& id, const std::string_view typeName) {
        if (IsAddedAssetId(id.Text())) return RequestAdded(id, typeName);
        const std::optional<std::size_t> index = FindCatalog(id);
        if (!index) return Refused(id, UnknownIdFailure(id));
        if (auto mismatch = TypeMismatchFailure(id, entries_[*index].catalog.type, typeName)) {
            return Refused(id, std::move(*mismatch));
        }
        std::vector<Job> jobs;
        std::shared_ptr<const HandleBody> body;
        {
            WriteGuard guard(lock_);
            auto [held, branch] = RequestLocked(*index);
            body = std::move(held);
            CountRequest(branch);
            Dispatch(jobs);
            BeginSubmit(jobs);
        }
        SubmitJobs(jobs);
        return body;
    }

    // ---- Added values (Bevy's Assets::insert with an AssetId::Uuid, assets.rs:325-333, id.rs:40) ----

    // A value put in by the caller under its key (AssetStore::Add): a new one, or the new value of the one alive under
    // the key. Refused (AddRefusal) with nothing put in.
    Base::Result<std::shared_ptr<const HandleBody>, AssetAddFailure> Add(const std::string_view key,
                                                                         const std::string_view typeName,
                                                                         std::shared_ptr<const void> value,
                                                                         const std::type_index type) {
        Garbage garbage; // the value replaced goes after the lock is released
        WriteGuard guard(lock_);
        ++counts_.adds;
        AddedValue* alive = added_.Find(key);
        if (auto refusal = AddRefusal(key, alive, typeName, type)) {
            ++counts_.addsRefused;
            return Base::Err(std::move(*refusal));
        }
        DeclareTypeName(typeName, type);
        ++version_;
        if (alive != nullptr) {
            ++counts_.addsReplaced;
            return added_.Replace(*alive, std::move(value), garbage.values).body;
        }
        ++counts_.addsNew;
        return added_.Insert(key, typeName, type, std::move(value));
    }

    // ---- Maintenance (5.5, 5.6) ----

    void Pump() {
        while (true) {
            std::vector<DropQueue::Drop> drops = drops_->TakeAll();
            if (drops.empty()) return;
            Garbage garbage;
            {
                WriteGuard guard(lock_);
                if (closed_) return;
                for (const DropQueue::Drop& drop : drops) TakeDrop(drop, garbage);
            }
            // Removed values (and the holds of their edges, which may push
            // more drops for the next round) go here, outside the lock.
        }
    }

    // ---- Jobs ----

    // The changed scan's job (StartChangedScan): counted as running, so Shutdown waits for it (O-15).
    void RunChangedScan() {
        {
            WriteGuard guard(lock_);
            if (closed_) return;
            running_.fetch_add(1);
        }
        const RunningJob counted(running_, runningMutex_, runningDone_);
        std::vector<AssetId> changed = ChangedSinceRead();
        WriteGuard guard(lock_);
        scanRunning_ = false;
        if (!closed_) scanResult_ = std::move(changed);
    }

    void Run(const Job job) {
        Started started;
        std::vector<Job> jobs;
        {
            WriteGuard guard(lock_);
            if (closed_) return;
            Entry& entry = entries_[job.entry];
            Info* info = entry.info.get();
            if (info == nullptr || info->jobAttempt != job.attempt) {
                // Removed, or a newer reload queued, before it started: nothing is read; the slot goes on.
                ++counts_.jobsCancelled;
                --inFlight_;
                Dispatch(jobs);
                BeginSubmit(jobs);
            } else {
                // A reload of a Loaded info keeps it Loaded with its value until the job is published.
                if (job.kind == JobKind::Load) {
                    info->state = AssetState::Loading;
                    ++version_;
                }
                started = Start(entry);
                if (job.kind == JobKind::Reload && info->stamped) started.lastRead = info->stamp;
                // Started: Shutdown waits for it to finish (O-15: when world_asset's OnDestroy returns, no job of
                // the store is still running).
                running_.fetch_add(1);
            }
        }
        if (!started.loader) {
            SubmitJobs(jobs);
            NotifyProgress();
            return;
        }
        const RunningJob counted(running_, runningMutex_, runningDone_);
        Outcome outcome = Execute(started);
        Complete(job, std::move(outcome));
    }

    // ---- Reloads (render-pipeline declaration 20, AS-15) ----

    void Reload(const AssetId& id) {
        std::vector<Job> jobs;
        {
            WriteGuard guard(lock_);
            ++counts_.reloads;
            // Only a catalog entry has a file to read again: an added value's id, in no catalog, is ignored.
            const std::optional<std::size_t> found = FindCatalog(id);
            Info* info = found ? entries_[*found].info.get() : nullptr;
            if (closed_ || info == nullptr) {
                ++counts_.reloadsIgnored;
                return;
            }
            const std::size_t index = *found;
            Entry& entry = entries_[index];
            switch (info->state) {
            case AssetState::Loaded:
                QueueJob(index, entry, *info, JobKind::Reload);
                ++counts_.reloadsQueued;
                break;
            case AssetState::Queued:
            case AssetState::Loading:
                // The first load may have read the old bytes: a new job, whose result alone is published.
                QueueJob(index, entry, *info, JobKind::Load);
                ++counts_.reloadsQueued;
                break;
            case AssetState::Failed:
                if (Rejudge(index, entry, *info)) {
                    ++counts_.reloadsQueued;
                } else {
                    ++counts_.reloadsIgnored;
                }
                break;
            default:
                ++counts_.reloadsIgnored;
                break;
            }
            Dispatch(jobs);
            BeginSubmit(jobs);
        }
        SubmitJobs(jobs);
    }

    std::vector<AssetId> ChangedSinceRead() const {
        struct Seen {
            AssetId id;
            std::string path;
            std::optional<FileStamp> stamp;
        };
        std::vector<Seen> alive;
        {
            ReadGuard guard(lock_);
            for (const Entry& entry : entries_) {
                if (!entry.info || !entry.info->stamped) continue;
                alive.push_back(Seen{entry.catalog.id, entry.catalog.path, entry.info->stamp});
            }
        }
        std::vector<AssetId> changed;
        for (const Seen& seen : alive) {
            const std::optional<FileStamp> now = StampOf(JoinContentRoot(options_.contentRoot, seen.path));
            if (now != seen.stamp) changed.push_back(seen.id);
        }
        return changed;
    }

    ChangedScan StartChangedScan() {
        {
            WriteGuard guard(lock_);
            if (closed_) return ChangedScan::Closed;
            if (executor_ == nullptr) return ChangedScan::NoExecutor;
            if (scanRunning_) return ChangedScan::Running;
            scanRunning_ = true;
            submitting_.fetch_add(1);
        }
        executor_->Submit([state = shared_from_this()] { state->RunChangedScan(); });
        {
            const std::lock_guard guard(submitMutex_);
            submitting_.fetch_sub(1);
        }
        submitDone_.notify_all();
        return ChangedScan::Started;
    }

    std::optional<std::vector<AssetId>> TakeChangedScan() {
        WriteGuard guard(lock_);
        std::optional<std::vector<AssetId>> found = std::move(scanResult_);
        scanResult_.reset();
        return found;
    }

    // ---- Loaders (5.4, 5.3 (B)) ----

    LoaderRegistrationResult RegisterLoader(std::shared_ptr<const ErasedLoader> loader) {
        std::vector<ParsedEntry> parsed = ParseSettingsFor(*loader);
        std::vector<Job> jobs;
        {
            WriteGuard guard(lock_);
            if (auto failure = CheckRegistration(*loader)) return Base::Err(std::move(*failure));
            InstallLoader(loader, parsed);
            Dispatch(jobs);
            BeginSubmit(jobs);
        }
        SubmitJobs(jobs);
        return {};
    }

    LoaderRegistrationResult PreregisterLoader(const std::type_index loaderType, const std::string_view typeName,
                                               const std::span<const std::string_view> formats) {
        WriteGuard guard(lock_);
        // The loader type already registered: it takes the formats it took then and no other, so a format it
        // does not take would wait for nothing.
        const ErasedLoader* registered = nullptr;
        for (const auto& [slot, loader] : loaders_) {
            if (loader->loaderType == loaderType) registered = loader.get();
        }
        for (const std::string_view format : formats) {
            const Slot slot{std::string(typeName), std::string(format)};
            if (registered != nullptr &&
                std::find(registered->formats.begin(), registered->formats.end(), format) == registered->formats.end()) {
                return Base::Err(LoaderRegistrationFailure::Make(
                    LoaderRegistrationFailureCode::FormatNotTaken,
                    "the loader is registered and does not take this format", slot.first + ", " + slot.second));
            }
            if (const auto loader = loaders_.find(slot); loader != loaders_.end() &&
                                                         loader->second->loaderType != loaderType) {
                return Base::Err(LoaderRegistrationFailure::Make(
                    LoaderRegistrationFailureCode::FormatTaken,
                    "another loader is registered for this type and format", slot.first + ", " + slot.second));
            }
            if (const auto other = preregistered_.find(slot); other != preregistered_.end() &&
                                                              other->second != loaderType) {
                return Base::Err(LoaderRegistrationFailure::Make(
                    LoaderRegistrationFailureCode::FormatPreregistered,
                    "another loader type is preregistered for this type and format", slot.first + ", " + slot.second));
            }
        }
        for (const std::string_view format : formats) {
            Slot slot{std::string(typeName), std::string(format)};
            if (!loaders_.contains(slot)) preregistered_.emplace(std::move(slot), loaderType);
        }
        return {};
    }

    // ---- Reads ----

    std::shared_ptr<const void> Read(const HandleBody* body, const std::type_index type) const {
        // Holds nothing, or is another store's (its life means nothing here).
        const HandleBody::Strong* hold = body != nullptr ? body->Hold() : nullptr;
        if (hold == nullptr || hold->drops != drops_) return nullptr;
        const AssetId& id = body->Id();
        ReadGuard guard(lock_);
        if (IsAddedAssetId(id.Text())) {
            const AddedValue* alive = added_.Find(AddedKeyOf(id));
            if (alive == nullptr || alive->life != hold->life || alive->type != type) return nullptr;
            return alive->value;
        }
        const Info* info = entries_[CatalogIndexOf(id)].info.get();
        if (info == nullptr || info->life != hold->life || info->state != AssetState::Loaded) return nullptr;
        if (!info->valueType || *info->valueType != type) return nullptr;
        return info->value;
    }

    std::uint64_t Version() const {
        ReadGuard guard(lock_);
        return version_;
    }

    std::optional<AssetSnapshot> Pull(const std::optional<std::uint64_t> lastVersion) const {
        std::uint64_t version = 0;
        std::vector<AssetRecord> records;
        {
            ReadGuard guard(lock_);
            if (lastVersion && *lastVersion == version_) return std::nullopt;
            version = version_;
            for (const Entry& entry : entries_) {
                if (entry.info) records.push_back(Record(entry));
            }
            const std::size_t catalogRecords = records.size();
            added_.ForEach([&](const AddedValue& alive) { records.push_back(Record(alive)); });
            // In id order, as the catalog's are in the catalog's order: not in the order of the map of added values.
            std::sort(records.begin() + static_cast<std::ptrdiff_t>(catalogRecords), records.end(),
                      [](const AssetRecord& left, const AssetRecord& right) { return left.id < right.id; });
        }
        return AssetSnapshot(version, std::move(records));
    }

    AssetStoreCounts Counts() const {
        AssetStoreCounts counts;
        {
            ReadGuard guard(lock_);
            counts = counts_;
            counts.jobsWaiting = waiting_.size();
            counts.jobsInFlight = inFlight_;
            counts.addedAlive = added_.Size();
        }
        counts.requestFailures = requestFailures_.load(std::memory_order_relaxed);
        counts.requests += counts.requestFailures;
        counts.fileReads = fileReads_.load(std::memory_order_relaxed);
        return counts;
    }

    AssetProbe Probe(const AssetId& id) const {
        AssetProbe probe;
        if (IsAddedAssetId(id.Text())) {
            ReadGuard guard(lock_);
            if (const AddedValue* alive = added_.Find(AddedKeyOf(id))) {
                probe.state = AssetState::Loaded;
                probe.life = alive->life;
                probe.dropsToSkip = alive->dropsToSkip;
            }
            return probe;
        }
        const std::optional<std::size_t> index = FindCatalog(id);
        if (!index) return probe;
        ReadGuard guard(lock_);
        const Entry& entry = entries_[*index];
        probe.life = entry.life;
        probe.attempts = entry.attempts;
        if (entry.info) {
            probe.state = entry.info->state;
            probe.dropsToSkip = entry.info->dropsToSkip;
        }
        return probe;
    }

    // ---- Shutdown (5.8, X-6) ----

    void Shutdown(const AssetShutdown mode) {
        if (mode == AssetShutdown::Drain) WaitUntilIdle();
        Garbage garbage;
        {
            WriteGuard guard(lock_);
            if (closed_) return;
            closed_ = true;
            drops_->Close();
            counts_.jobsDiscarded += waiting_.size() + inFlight_;
            waiting_.clear();
            inFlight_ = 0;
            for (Entry& entry : entries_) {
                if (!entry.info) continue;
                garbage.infos.push_back(std::move(entry.info));
                ++entry.life;
            }
            counts_.addedDiscarded += added_.Clear(garbage.values);
            ++version_;
        }
        {
            // Jobs already in a loader finish (in both modes), find the store shut down and keep nothing; their
            // values are destroyed before they count down.
            std::unique_lock wait(runningMutex_);
            runningDone_.wait(wait, [this] { return running_.load() == 0; });
        }
        std::unique_lock wait(submitMutex_);
        submitDone_.wait(wait, [this] { return submitting_.load() == 0; });
    }

private:
    // ---- Under the lock ----

    // 5.5's judgment of an entry: BadSettings first; then a loader (and an
    // executor to run it), a preregistration, or NoLoader.
    Judgment Judge(const Entry& entry) const {
        if (entry.badSettings) return Judgment{AssetState::Failed, entry.badSettings};
        if (loaders_.contains(entry.slot)) {
            if (executor_ == nullptr) {
                return Judgment{AssetState::Failed,
                                AssetLoadFailure::Make(AssetLoadFailureCode::NoExecutor,
                                                       "the store has no executor to run the job",
                                                       entry.catalog.id.Text())};
            }
            return Judgment{AssetState::Queued, std::nullopt};
        }
        if (preregistered_.contains(entry.slot)) return Judgment{AssetState::WaitingForLoader, std::nullopt};
        return Judgment{AssetState::Failed, NoLoaderFailure(entry)};
    }

    // Sets an info that holds no value (new, Failed or waiting) to a judgment;
    // a Queued one gets a job and one more attempt. True when a job was queued.
    bool Apply(const std::size_t index, Entry& entry, Info& info, Judgment judgment) {
        info.state = judgment.state;
        info.failure = std::move(judgment.failure);
        info.sourceDigest.reset();
        if (info.state != AssetState::Queued) return false;
        QueueJob(index, entry, info, JobKind::Load);
        return true;
    }

    // One more attempt and its job; an older job of the info is cancelled by it (its attempt is no longer the last).
    void QueueJob(const std::size_t index, Entry& entry, Info& info, const JobKind kind) {
        ++entry.attempts;
        ++counts_.jobsQueued;
        info.jobAttempt = entry.attempts;
        waiting_.push_back(Job{index, entry.attempts, kind});
    }

    // A Failed info is judged again on a request (5.5), as a new one would
    // be: BadSettings stays Failed (Judge gives it again), NoLoader becomes
    // Queued or WaitingForLoader once there is a loader or a
    // preregistration, the rest is queued. True when a job was queued.
    bool Rejudge(const std::size_t index, Entry& entry, Info& info) {
        if (info.state != AssetState::Failed) return false;
        Judgment judgment = Judge(entry);
        if (judgment.state == AssetState::Failed && judgment.failure->code == info.failure->code) return false;
        ++version_;
        return Apply(index, entry, info, std::move(judgment));
    }

    // A request of a catalog entry: Bevy's get_or_create_path_handle (server/info.rs:274-310). No info makes a new
    // life; an alive one is judged again when Failed and then held (HoldAlive).
    std::pair<std::shared_ptr<const HandleBody>, Branch> RequestLocked(const std::size_t index) {
        Entry& entry = entries_[index];
        if (!entry.info) {
            auto created = std::make_unique<Info>();
            created->life = entry.life;
            auto body = NewBody(entry.catalog.id, entry.life, drops_, created->body);
            Info& info = *created;
            entry.info = std::move(created);
            Apply(index, entry, info, Judge(entry));
            ++version_;
            if (info.state == AssetState::Queued) return {body, Branch::NewQueued};
            if (info.state == AssetState::WaitingForLoader) return {body, Branch::NewWaiting};
            switch (info.failure->code) {
            case AssetLoadFailureCode::BadSettings: return {body, Branch::NewBadSettings};
            case AssetLoadFailureCode::NoExecutor: return {body, Branch::NewNoExecutor};
            default: return {body, Branch::NewNoLoader};
            }
        }
        Info& info = *entry.info;
        const bool reloading = Rejudge(index, entry, info);
        Held held = HoldAlive(entry.catalog.id, info.life, info.body, info.dropsToSkip, drops_);
        if (held.revived) return {std::move(held.body), reloading ? Branch::ReviveReloading : Branch::Revive};
        return {std::move(held.body), reloading ? Branch::HitReloading : Branch::Hit};
    }

    // A request of an added value's id: held while the value is alive (a hit, or a revival after the last Handle went
    // and before maintenance); never a new life (there is no file to read it again), so once removed its id names
    // nothing.
    std::shared_ptr<const HandleBody> RequestAdded(const AssetId& id, const std::string_view typeName) {
        WriteGuard guard(lock_);
        AddedValue* alive = added_.Find(AddedKeyOf(id));
        if (alive == nullptr) return Refused(id, UnknownIdFailure(id));
        if (auto mismatch = TypeMismatchFailure(id, alive->typeName, typeName)) return Refused(id, std::move(*mismatch));
        Held held = added_.Hold(*alive);
        CountRequest(held.revived ? Branch::Revive : Branch::Hit);
        return std::move(held.body);
    }

    void CountRequest(const Branch branch) {
        ++counts_.requests;
        switch (branch) {
        case Branch::Hit: ++counts_.hits; break;
        case Branch::HitReloading: ++counts_.hits; ++counts_.hitsReloading; break;
        case Branch::Revive: ++counts_.revives; break;
        case Branch::ReviveReloading: ++counts_.revives; ++counts_.revivesReloading; break;
        case Branch::NewQueued: ++counts_.newLives; ++counts_.newLivesQueued; break;
        case Branch::NewWaiting: ++counts_.newLives; ++counts_.newLivesWaiting; break;
        case Branch::NewNoLoader: ++counts_.newLives; ++counts_.newLivesNoLoader; break;
        case Branch::NewBadSettings: ++counts_.newLives; ++counts_.newLivesBadSettings; break;
        case Branch::NewNoExecutor: ++counts_.newLives; ++counts_.newLivesNoExecutor; break;
        }
    }

    // Moves waiting jobs into jobs while the in-flight limit allows; after
    // shutdown, discards them.
    void Dispatch(std::vector<Job>& jobs) {
        if (closed_) {
            counts_.jobsDiscarded += waiting_.size();
            waiting_.clear();
            return;
        }
        while (!waiting_.empty() && (options_.maxInFlight == 0 || inFlight_ < options_.maxInFlight)) {
            jobs.push_back(waiting_.front());
            waiting_.pop_front();
            ++inFlight_;
        }
    }

    void BeginSubmit(const std::vector<Job>& jobs) {
        if (!jobs.empty()) submitting_.fetch_add(1);
    }

    void TakeDrop(const DropQueue::Drop& drop, Garbage& garbage) {
        ++counts_.dropsTaken;
        if (IsAddedAssetId(drop.id.Text())) {
            switch (added_.TakeDrop(AddedKeyOf(drop.id), drop.life, garbage.values)) {
            case AddedValues::DropOutcome::Stale: ++counts_.dropsStale; return;
            case AddedValues::DropOutcome::Skipped: ++counts_.dropsSkipped; return;
            case AddedValues::DropOutcome::Removed:
                // Its id names nothing now; an Add of its key is a new value, with a new life.
                ++counts_.removals;
                ++counts_.addedRemoved;
                ++version_;
                return;
            }
            GYO_UNREACHABLE();
        }
        Entry& entry = entries_[CatalogIndexOf(drop.id)];
        Info* info = entry.info.get();
        if (info == nullptr || info->life != drop.life) {
            ++counts_.dropsStale;
            return;
        }
        if (info->dropsToSkip > 0) {
            --info->dropsToSkip;
            ++counts_.dropsSkipped;
            return;
        }
        garbage.infos.push_back(std::move(entry.info));
        ++entry.life;
        ++counts_.removals;
        ++version_;
    }

    // ---- Ids ----

    // The catalog entry an id names, by its index in the catalog's table; nothing for any other id (an added value's
    // included: no catalog id has that form). Without the lock: the catalog is fixed.
    [[nodiscard]] std::optional<std::size_t> FindCatalog(const AssetId& id) const {
        const auto found = byId_.find(id);
        if (found == byId_.end()) return std::nullopt;
        return found->second;
    }

    // The index of a catalog id a body of this store holds (it holds an entry of the catalog).
    [[nodiscard]] std::size_t CatalogIndexOf(const AssetId& id) const {
        const std::optional<std::size_t> index = FindCatalog(id);
        GYO_ASSERT(index && "a body of the store names an id in no catalog");
        return *index;
    }

    // ---- Type names ----

    // Whether a C++ type other than type declared typeName (a loader or an Add): a type name is one C++ type's.
    [[nodiscard]] bool TypeNameTakenFrom(const std::string_view typeName, const std::type_index type) const {
        const auto owner = typeNameOwners_.find(typeName);
        return owner != typeNameOwners_.end() && owner->second != type;
    }

    void DeclareTypeName(const std::string_view typeName, const std::type_index type) {
        if (!typeNameOwners_.contains(typeName)) typeNameOwners_.emplace(std::string(typeName), type);
    }

    // Why an Add is refused, or nothing (under the lock): the store has shut down; the type name is another C++
    // type's (a loader's or an earlier Add's); the key is alive under another type name.
    std::optional<AssetAddFailure> AddRefusal(const std::string_view key, const AddedValue* alive,
                                              const std::string_view typeName, const std::type_index type) const {
        if (closed_) {
            return AssetAddFailure::Make(AssetAddFailureCode::StoreClosed, "the store has shut down; nothing is put in",
                                         std::string(key));
        }
        if (TypeNameTakenFrom(typeName, type)) {
            return AssetAddFailure::Make(AssetAddFailureCode::TypeNameTaken, std::string(kTypeNameTaken),
                                         std::string(key) + ": " + std::string(typeName));
        }
        if (alive != nullptr && alive->typeName != typeName) {
            return AssetAddFailure::Make(AssetAddFailureCode::TypeMismatch, "the key is alive under another type name",
                                         std::string(key) + ": " + std::string(typeName) + ", alive as " +
                                             alive->typeName);
        }
        return std::nullopt;
    }

    // ---- Refusals at the request level ----

    // Holds nothing and pushes nothing; counted apart from the lock (requestFailures_).
    std::shared_ptr<const HandleBody> Refused(const AssetId& id, AssetLoadFailure failure) {
        requestFailures_.fetch_add(1, std::memory_order_relaxed);
        return std::make_shared<const HandleBody>(id, std::move(failure));
    }

    static AssetLoadFailure UnknownIdFailure(const AssetId& id) {
        return AssetLoadFailure::Make(AssetLoadFailureCode::UnknownId,
                                      "the id names no catalog entry and no added value alive", id.Text());
    }

    static std::optional<AssetLoadFailure> TypeMismatchFailure(const AssetId& id, const std::string_view itemType,
                                                               const std::string_view typeName) {
        if (itemType == typeName) return std::nullopt;
        return AssetLoadFailure::Make(AssetLoadFailureCode::TypeMismatch, "the type is not the item's type",
                                      id.Text() + ": " + std::string(typeName) + ", the item is " +
                                          std::string(itemType));
    }

    Started Start(const Entry& entry) const {
        Started started;
        started.id = entry.catalog.id;
        started.path = entry.catalog.path;
        started.loader = loaders_.at(entry.slot);
        started.settings = entry.settings;
        started.maxBytes = started.loader->defaultMaxBytes;
        for (const AssetByteLimit& limit : options_.byteLimits) {
            if (limit.type == entry.slot.first && limit.format == entry.slot.second) started.maxBytes = limit.maxBytes;
        }
        return started;
    }

    // ---- Outside the lock ----

    Outcome Execute(const Started& started) {
        Outcome outcome;
        // The stamp before the read: a change after it is always seen by the next comparison (at worst one reload
        // more). A reload of a file whose stamp is the one its last read saw reads nothing: one change seen twice, or
        // a watch reporting a file written before it opened, replaces no value.
        const std::string path = JoinContentRoot(options_.contentRoot, started.path);
        outcome.stamp = StampOf(path);
        if (started.lastRead && *started.lastRead == outcome.stamp) {
            outcome.unchanged = true;
            return outcome;
        }
        fileReads_.fetch_add(1, std::memory_order_relaxed);
        std::vector<std::byte> bytes;
        // Reading and hashing can throw (std::bad_alloc for a large file): the job still fails with a code and
        // Complete gives its in-flight slot back.
        try {
            auto read = ReadWholeFile(path, started.maxBytes);
            if (!read) {
                outcome.failure = AssetLoadFailure::Make(FromFileRead(read.error().code), read.error().message,
                                                         Base::CauseDetail(read.error(), started.id.Text()));
                return outcome;
            }
            bytes = std::move(*read);
            if (options_.sourceDigest) outcome.sourceDigest = Base::Sha256(bytes);
        } catch (const std::exception& error) {
            outcome.sourceDigest.reset();
            outcome.failure = AssetLoadFailure::Make(AssetLoadFailureCode::ReadFailed, "reading the file threw",
                                                     started.id.Text() + ": " + error.what());
            return outcome;
        } catch (...) {
            outcome.sourceDigest.reset();
            outcome.failure =
                AssetLoadFailure::Make(AssetLoadFailureCode::ReadFailed, "reading the file threw", started.id.Text());
            return outcome;
        }
        LoadContext context(started.id, started.path, started.maxBytes, this);
        try {
            LoadedValue loaded = started.loader->Load(bytes, started.settings.get(), context);
            if (loaded.failure) {
                outcome.failure = std::move(loaded.failure);
                return outcome;
            }
            outcome.value = std::move(loaded.value);
            outcome.valueType = started.loader->outputType;
            outcome.references = context.References();
        } catch (const std::exception& error) {
            outcome.failure =
                AssetLoadFailure::Make(AssetLoadFailureCode::LoaderThrew, "the loader threw",
                                       started.id.Text() + ": " + error.what());
            return outcome;
        } catch (...) {
            outcome.failure = AssetLoadFailure::Make(AssetLoadFailureCode::LoaderThrew, "the loader threw",
                                                     started.id.Text());
            return outcome;
        }
        return outcome;
    }

    // A job finished (5.5 "工作完成"): written under the lock when the life and the attempt are still the job's,
    // cancelled otherwise. A reload of a Loaded info replaces its value or records the failure and keeps it
    // (render-pipeline declaration 20, AS-10 (b), AS-15).
    void Complete(const Job job, Outcome outcome) {
        Garbage garbage;
        std::vector<Job> jobs;
        {
            WriteGuard guard(lock_);
            if (closed_) {
                garbage.values.push_back(std::move(outcome.value));
                return;
            }
            --inFlight_;
            Entry& entry = entries_[job.entry];
            Info* info = entry.info.get();
            const bool current = info != nullptr && info->jobAttempt == job.attempt;
            if (!current) {
                ++counts_.jobsCancelled;
                garbage.values.push_back(std::move(outcome.value));
            } else if (outcome.unchanged) {
                ++counts_.jobsCancelled;
                ++counts_.reloadsUnchanged;
            } else {
                info->stamp = outcome.stamp;
                info->stamped = true;
                if (job.kind == JobKind::Reload) {
                    CompleteReload(job, *info, std::move(outcome), garbage);
                } else if (outcome.failure) {
                    info->state = AssetState::Failed;
                    info->failure = std::move(outcome.failure);
                    info->sourceDigest = std::move(outcome.sourceDigest);
                    ++counts_.jobsFailed;
                    ++version_;
                } else {
                    Publish(*info, std::move(outcome.value), outcome.valueType, std::move(outcome.sourceDigest),
                            garbage);
                    ++counts_.jobsLoaded;
                    AddEdges(job.entry, std::move(outcome.references));
                    MarkCycles(job.entry, garbage);
                    ++version_;
                }
            }
            Dispatch(jobs);
            BeginSubmit(jobs);
        }
        SubmitJobs(jobs);
        NotifyProgress();
    }

    // An info becomes Loaded with a value: the first (revision 1) or one that replaces the value it held (one more
    // revision; the old value goes after the lock is released). A job's first value, or a reload's.
    static void Publish(Info& info, std::shared_ptr<const void> value, const std::optional<std::type_index> valueType,
                        std::optional<std::string> sourceDigest, Garbage& garbage) {
        if (info.value) garbage.values.push_back(std::move(info.value));
        info.state = AssetState::Loaded;
        info.value = std::move(value);
        info.valueType = valueType;
        info.sourceDigest = std::move(sourceDigest);
        ++info.revision;
    }

    void CompleteReload(const Job job, Info& info, Outcome outcome, Garbage& garbage) {
        if (outcome.failure) {
            info.reloadFailure = std::move(outcome.failure);
            info.reloadAttempt = job.attempt;
            ++counts_.jobsFailed;
            ++counts_.reloadsFailed;
            ++version_;
            return;
        }
        Publish(info, std::move(outcome.value), outcome.valueType, std::move(outcome.sourceDigest), garbage);
        info.reloadFailure.reset();
        info.reloadAttempt = 0;
        ++counts_.jobsLoaded;
        ++counts_.reloadsReplaced;
        // New edges first (a dependency both values reference is never let go in between), then the old ones.
        std::vector<Edge> old = std::move(info.edges);
        info.edges.clear();
        AddEdges(job.entry, std::move(outcome.references));
        for (Edge& edge : old) {
            if (edge.hold) garbage.holds.push_back(std::move(edge.hold));
        }
        MarkCycles(job.entry, garbage);
        ReleaseBrokenCycles();
        ++version_;
    }

    // 5.17's cycles after edges were replaced: a Cyclic edge whose target no longer reaches its parent is in no
    // cycle now. It holds its target again (a request's three branches) and its count moves back from
    // referenceCyclic to the branch's (AS-8, AS-13).
    void ReleaseBrokenCycles() {
        const auto graphEdge = [](const Edge& edge) {
            return edge.target != kNoEntry && (edge.view.status == EdgeStatus::Held ||
                                               edge.view.status == EdgeStatus::Cyclic);
        };
        const auto reaches = [&](const std::size_t from, const std::size_t to) {
            std::unordered_set<std::size_t> seen{from};
            std::vector<std::size_t> stack{from};
            while (!stack.empty()) {
                const std::size_t node = stack.back();
                stack.pop_back();
                if (node == to) return true;
                const Info* info = entries_[node].info.get();
                if (info == nullptr) continue;
                for (const Edge& edge : info->edges) {
                    if (graphEdge(edge) && seen.insert(edge.target).second) stack.push_back(edge.target);
                }
            }
            return false;
        };
        for (std::size_t index = 0; index < entries_.size(); ++index) {
            Info* info = entries_[index].info.get();
            if (info == nullptr) continue;
            for (std::size_t e = 0; e < info->edges.size(); ++e) {
                if (info->edges[e].view.status != EdgeStatus::Cyclic) continue;
                if (reaches(info->edges[e].target, index)) continue;
                const std::size_t target = info->edges[e].target;
                auto [body, branch] = RequestLocked(target);
                // RequestLocked may make an info and so move nothing here, but take the edge again by index.
                Edge& edge = entries_[index].info->edges[e];
                edge.view.status = EdgeStatus::Held;
                edge.view.failure.reset();
                edge.hold = std::move(body);
                --counts_.referenceCyclic;
                edge.kind = CountReference(branch);
            }
        }
    }

    // 5.17 "一條引用怎麼判": path, catalog, type name, loader or
    // preregistration (else skipped); then a request's three branches.
    void AddEdges(const std::size_t parentIndex, std::vector<DeclaredReference> references) {
        Info& parent = *entries_[parentIndex].info;
        for (DeclaredReference& reference : references) {
            Edge edge;
            edge.view.target = reference.id;
            edge.view.reference = std::move(reference);
            const DeclaredReference& declared = edge.view.reference;
            ++counts_.references;
            const auto failEdge = [&](const AssetLoadFailureCode code) {
                edge.view.status = EdgeStatus::Failed;
                edge.view.failure = code;
                edge.kind = EdgeKind::Failed;
                ++counts_.referenceFailures;
            };
            const std::optional<std::size_t> found = FindCatalog(declared.id);
            if (declared.failure) {
                failEdge(FromReference(*declared.failure));
            } else if (IsAddedAssetId(declared.id.Text())) {
                // What a loaded asset depends on is content: never a value put in with Add, alive or not.
                failEdge(AssetLoadFailureCode::ReferenceToAddedValue);
            } else if (!found) {
                failEdge(AssetLoadFailureCode::UnknownId);
            } else if (entries_[*found].catalog.type != declared.typeName) {
                failEdge(AssetLoadFailureCode::TypeMismatch);
            } else if (const Slot& slot = entries_[*found].slot;
                       !loaders_.contains(slot) && !preregistered_.contains(slot)) {
                edge.view.status = EdgeStatus::Skipped;
                edge.kind = EdgeKind::Skipped;
                ++counts_.referenceSkipped;
            } else {
                edge.target = *found;
                edge.view.status = EdgeStatus::Held;
                auto [body, branch] = RequestLocked(*found);
                edge.hold = std::move(body);
                edge.kind = CountReference(branch);
            }
            parent.edges.push_back(std::move(edge));
        }
    }

    EdgeKind CountReference(const Branch branch) {
        switch (branch) {
        case Branch::Hit:
        case Branch::HitReloading: ++counts_.referenceHits; return EdgeKind::Hit;
        case Branch::Revive:
        case Branch::ReviveReloading: ++counts_.referenceRevives; return EdgeKind::Revive;
        case Branch::NewQueued:
            ++counts_.referenceNewLives;
            ++counts_.referenceNewLivesQueued;
            return EdgeKind::NewQueued;
        case Branch::NewWaiting:
            ++counts_.referenceNewLives;
            ++counts_.referenceNewLivesWaiting;
            return EdgeKind::NewWaiting;
        case Branch::NewBadSettings:
            ++counts_.referenceNewLives;
            ++counts_.referenceNewLivesBadSettings;
            return EdgeKind::NewBadSettings;
        case Branch::NewNoExecutor:
            ++counts_.referenceNewLives;
            ++counts_.referenceNewLivesNoExecutor;
            return EdgeKind::NewNoExecutor;
        case Branch::NewNoLoader: break;
        }
        // A held edge passed the loader-or-preregistration step.
        GYO_UNREACHABLE();
    }

    void UncountReference(const EdgeKind kind) {
        switch (kind) {
        case EdgeKind::Hit: --counts_.referenceHits; return;
        case EdgeKind::Revive: --counts_.referenceRevives; return;
        case EdgeKind::NewQueued:
            --counts_.referenceNewLives;
            --counts_.referenceNewLivesQueued;
            return;
        case EdgeKind::NewWaiting:
            --counts_.referenceNewLives;
            --counts_.referenceNewLivesWaiting;
            return;
        case EdgeKind::NewBadSettings:
            --counts_.referenceNewLives;
            --counts_.referenceNewLivesBadSettings;
            return;
        case EdgeKind::NewNoExecutor:
            --counts_.referenceNewLives;
            --counts_.referenceNewLivesNoExecutor;
            return;
        case EdgeKind::Skipped:
        case EdgeKind::Failed: break;
        }
        GYO_UNREACHABLE();
    }

    // 5.17 "循環引用": only the edges of `added` are new, so a new strongly
    // connected component contains it: the nodes it reaches that also reach it.
    // Every held edge inside becomes Cyclic and lets go; an edge marked so
    // stays so (it is still an edge of the graph) until its parent's life ends.
    void MarkCycles(const std::size_t added, Garbage& garbage) {
        const auto graphEdge = [](const Edge& edge) {
            return edge.target != kNoEntry && (edge.view.status == EdgeStatus::Held ||
                                               edge.view.status == EdgeStatus::Cyclic);
        };
        // A new component contains one of added's edges: none, no new cycle (and no walk over every info).
        const std::vector<Edge>& addedEdges = entries_[added].info->edges;
        if (std::none_of(addedEdges.begin(), addedEdges.end(), graphEdge)) return;
        std::unordered_set<std::size_t> forward{added};
        std::vector<std::size_t> stack{added};
        while (!stack.empty()) {
            const std::size_t node = stack.back();
            stack.pop_back();
            const Info* info = entries_[node].info.get();
            if (info == nullptr) continue;
            for (const Edge& edge : info->edges) {
                if (graphEdge(edge) && forward.insert(edge.target).second) stack.push_back(edge.target);
            }
        }
        std::unordered_map<std::size_t, std::vector<std::size_t>> reverse;
        for (std::size_t index = 0; index < entries_.size(); ++index) {
            const Info* info = entries_[index].info.get();
            if (info == nullptr) continue;
            for (const Edge& edge : info->edges) {
                if (graphEdge(edge)) reverse[edge.target].push_back(index);
            }
        }
        std::unordered_set<std::size_t> component{added};
        stack.assign(1, added);
        while (!stack.empty()) {
            const std::size_t node = stack.back();
            stack.pop_back();
            const auto sources = reverse.find(node);
            if (sources == reverse.end()) continue;
            for (const std::size_t source : sources->second) {
                if (forward.contains(source) && component.insert(source).second) stack.push_back(source);
            }
        }
        for (const std::size_t member : component) {
            Info* info = entries_[member].info.get();
            if (info == nullptr) continue;
            for (Edge& edge : info->edges) {
                if (edge.view.status != EdgeStatus::Held || !component.contains(edge.target)) continue;
                edge.view.status = EdgeStatus::Cyclic;
                edge.view.failure = AssetLoadFailureCode::CyclicReference;
                UncountReference(edge.kind);
                ++counts_.referenceCyclic;
                garbage.holds.push_back(std::move(edge.hold));
            }
        }
    }

    std::optional<LoaderRegistrationFailure> CheckRegistration(const ErasedLoader& loader) const {
        if (TypeNameTakenFrom(loader.typeName, loader.outputType)) {
            return LoaderRegistrationFailure::Make(LoaderRegistrationFailureCode::TypeNameTaken,
                                                   std::string(kTypeNameTaken), loader.typeName);
        }
        for (const std::string& format : loader.formats) {
            const Slot slot{loader.typeName, format};
            if (const auto other = loaders_.find(slot);
                other != loaders_.end() && other->second->loaderType != loader.loaderType) {
                return LoaderRegistrationFailure::Make(LoaderRegistrationFailureCode::FormatTaken,
                                                       "another loader is registered for this type and format",
                                                       slot.first + ", " + slot.second);
            }
            if (const auto other = preregistered_.find(slot);
                other != preregistered_.end() && other->second != loader.loaderType) {
                return LoaderRegistrationFailure::Make(
                    LoaderRegistrationFailureCode::FormatPreregistered,
                    "another loader type is preregistered for this type and format", slot.first + ", " + slot.second);
            }
        }
        return std::nullopt;
    }

    // Puts the loader in the table, writes the settings it read for its new
    // pairs, ends its preregistrations and judges the infos that waited.
    void InstallLoader(const std::shared_ptr<const ErasedLoader>& loader, std::vector<ParsedEntry>& parsed) {
        DeclareTypeName(loader->typeName, loader->outputType);
        std::set<Slot> changed;
        for (const std::string& format : loader->formats) {
            Slot slot{loader->typeName, format};
            if (loaders_.emplace(slot, loader).second) changed.insert(std::move(slot));
        }
        for (ParsedEntry& entry : parsed) {
            Entry& target = entries_[entry.entry];
            if (!changed.contains(target.slot)) continue;
            target.settings = std::move(entry.result.settings);
            target.badSettings = std::move(entry.result.failure);
        }
        // Its preregistrations end; the waiters of formats it does not take
        // become NoLoader (5.4).
        for (auto preregistration = preregistered_.begin(); preregistration != preregistered_.end();) {
            if (preregistration->second != loader->loaderType) {
                ++preregistration;
                continue;
            }
            changed.insert(preregistration->first);
            preregistration = preregistered_.erase(preregistration);
        }
        for (std::size_t index = 0; index < entries_.size(); ++index) {
            Entry& entry = entries_[index];
            if (!entry.info || entry.info->state != AssetState::WaitingForLoader) continue;
            if (!changed.contains(entry.slot)) continue;
            Apply(index, entry, *entry.info, Judge(entry));
            ++version_;
        }
    }

    // ---- Outside the lock ----

    std::vector<ParsedEntry> ParseSettingsFor(const ErasedLoader& loader) const {
        std::vector<ParsedEntry> parsed;
        for (std::size_t index = 0; index < entries_.size(); ++index) {
            const Entry& entry = entries_[index];
            if (entry.slot.first != loader.typeName) continue;
            if (std::find(loader.formats.begin(), loader.formats.end(), entry.slot.second) == loader.formats.end()) {
                continue;
            }
            const std::optional<std::string_view> json =
                entry.catalog.settings ? std::optional<std::string_view>(*entry.catalog.settings) : std::nullopt;
            ParsedSettings result;
            try {
                result = loader.ParseSettings(json);
            } catch (const std::exception& error) {
                result.failure = AssetLoadFailure::Make(AssetLoadFailureCode::BadSettings,
                                                        "the loader threw reading the settings",
                                                        entry.catalog.id.Text() + ": " + error.what());
            } catch (...) {
                result.failure = AssetLoadFailure::Make(AssetLoadFailureCode::BadSettings,
                                                        "the loader threw reading the settings",
                                                        entry.catalog.id.Text());
            }
            if (result.failure) result.failure->detail = entry.catalog.id.Text() + "; " + result.failure->detail;
            parsed.push_back(ParsedEntry{index, std::move(result)});
        }
        return parsed;
    }

    void SubmitJobs(const std::vector<Job>& jobs) {
        if (jobs.empty()) return;
        for (const Job& job : jobs) {
            executor_->Submit([state = shared_from_this(), job] { state->Run(job); });
        }
        {
            const std::lock_guard guard(submitMutex_);
            submitting_.fetch_sub(1);
        }
        submitDone_.notify_all();
    }

    void NotifyProgress() {
        {
            const std::lock_guard guard(progressMutex_);
            ++progress_;
        }
        progressChanged_.notify_all();
    }

    void WaitUntilIdle() {
        while (true) {
            std::uint64_t seen = 0;
            {
                const std::lock_guard guard(progressMutex_);
                seen = progress_;
            }
            {
                ReadGuard guard(lock_);
                if (closed_ || (waiting_.empty() && inFlight_ == 0)) return;
            }
            std::unique_lock wait(progressMutex_);
            progressChanged_.wait(wait, [&] { return progress_ != seen; });
        }
    }

    static AssetRecord Record(const Entry& entry) {
        const Info& info = *entry.info;
        AssetRecord record;
        record.id = entry.catalog.id;
        record.type = entry.catalog.type;
        record.life = info.life;
        record.attempts = entry.attempts;
        record.revision = info.revision;
        record.state = info.state;
        record.value = info.value;
        record.valueType = info.valueType;
        record.failure = info.failure;
        record.sourceDigest = info.sourceDigest;
        record.edges.reserve(info.edges.size());
        for (const Edge& edge : info.edges) record.edges.push_back(edge.view);
        record.reloadFailure = info.reloadFailure;
        record.reloadAttempt = info.reloadAttempt;
        return record;
    }

    static AssetRecord Record(const AddedValue& alive) {
        AssetRecord record;
        record.id = alive.id;
        record.type = alive.typeName;
        record.life = alive.life;
        record.revision = alive.revision;
        record.state = AssetState::Loaded;
        record.value = alive.value;
        record.valueType = alive.type;
        return record;
    }

    // Fixed at construction.
    const AssetStoreOptions options_;
    AssetExecutor* const executor_;
    std::vector<Entry> entries_;
    std::unordered_map<AssetId, std::size_t> byId_;
    std::unordered_map<std::string, std::vector<AssetId>> byPath_;
    const std::shared_ptr<DropQueue> drops_;

    // Guarded by lock_ (the parts of entries_ that change, too).
    StoreLock lock_;
    std::map<Slot, std::shared_ptr<const ErasedLoader>> loaders_;
    std::map<Slot, std::type_index> preregistered_;
    // Which C++ type declared each type name (a loader or an Add); looked up by a std::string_view.
    std::map<std::string, std::type_index, std::less<>> typeNameOwners_;
    std::deque<Job> waiting_;
    std::size_t inFlight_ = 0;
    // The values put in with Add.
    AddedValues added_{drops_};
    bool closed_ = false;
    std::uint64_t version_ = 1;
    AssetStoreCounts counts_;
    // The changed scan (StartChangedScan): one at a time; its result waits for TakeChangedScan.
    bool scanRunning_ = false;
    std::optional<std::vector<AssetId>> scanResult_;

    // Not guarded by lock_.
    std::atomic<std::uint64_t> requestFailures_{0};
    std::atomic<std::uint64_t> fileReads_{0};
    // Rounds of SubmitJobs under way: incremented under lock_ (so none starts
    // after shutdown), decremented under submitMutex_.
    std::atomic<std::size_t> submitting_{0};
    std::mutex submitMutex_;
    std::condition_variable submitDone_;
    // Jobs started (past the life check, into the file and the loader) and not yet through Complete:
    // incremented under lock_ (so none starts after shutdown), decremented under runningMutex_.
    std::atomic<std::size_t> running_{0};
    std::mutex runningMutex_;
    std::condition_variable runningDone_;
    std::uint64_t progress_ = 0;
    std::mutex progressMutex_;
    std::condition_variable progressChanged_;
};

LoaderRegistrationResult RegisterLoader(StoreState& state, std::shared_ptr<const ErasedLoader> loader) {
    return state.RegisterLoader(std::move(loader));
}

LoaderRegistrationResult PreregisterLoader(StoreState& state, const std::type_index loaderType,
                                           const std::string_view typeName,
                                           const std::span<const std::string_view> formats) {
    return state.PreregisterLoader(loaderType, typeName, formats);
}

std::shared_ptr<const HandleBody> Request(StoreState& state, const AssetId& id, const std::string_view typeName) {
    return state.Request(id, typeName);
}

Base::Result<std::shared_ptr<const HandleBody>, AssetAddFailure> Add(StoreState& state, const std::string_view key,
                                                                     const std::string_view typeName,
                                                                     std::shared_ptr<const void> value,
                                                                     const std::type_index type) {
    return state.Add(key, typeName, std::move(value), type);
}

std::shared_ptr<const void> Read(const StoreState& state, const HandleBody* body, const std::type_index type) {
    return state.Read(body, type);
}

AssetStoreCounts Counts(const StoreState& state) { return state.Counts(); }

AssetProbe Probe(const StoreState& state, const AssetId& id) { return state.Probe(id); }

} // namespace Detail

AssetStore::AssetStore(const std::span<const CatalogEntry> entries, AssetStoreOptions options,
                       AssetExecutor* executor)
    : state_(std::make_shared<Detail::StoreState>(entries, std::move(options), executor)) {}

AssetStore::~AssetStore() { Shutdown(AssetShutdown::Discard); }

void AssetStore::Pump() { state_->Pump(); }

void AssetStore::Reload(const AssetId& id) { state_->Reload(id); }

std::vector<AssetId> AssetStore::ChangedSinceRead() const { return state_->ChangedSinceRead(); }

ChangedScan AssetStore::StartChangedScan() { return state_->StartChangedScan(); }

std::optional<std::vector<AssetId>> AssetStore::TakeChangedScan() { return state_->TakeChangedScan(); }

std::uint64_t AssetStore::Version() const { return state_->Version(); }

AssetSnapshot AssetStore::Snapshot() const { return *state_->Pull(std::nullopt); }

std::optional<AssetSnapshot> AssetStore::PullIfChanged(const std::uint64_t lastVersion) const {
    return state_->Pull(lastVersion);
}

AssetStoreCounts AssetStore::Counts() const { return state_->Counts(); }

AssetProbe AssetStore::Probe(const AssetId& id) const { return state_->Probe(id); }

void AssetStore::Shutdown(const AssetShutdown mode) { state_->Shutdown(mode); }

} // namespace GYO::Engine::Asset
