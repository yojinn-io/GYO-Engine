#include "../../common/FileSystemPolling.hpp"
#include "../../common/FileWatchQueue.hpp"
#include "../../common/Paths.hpp"

#include "engine/os/Files.hpp"

#include <string>
#include <system_error>
#include <utility>

#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <sys/mount.h>
#include <sys/param.h>

// FileWatch's native backend on macOS: an FSEvents stream with file-level
// events, delivered on a serial dispatch queue this watch owns. The callback is
// an OS callback (Design Invariant 6 as Design Invariant 12 extends it): it may
// take this watch's queue lock and allocate, all of it inside one try, and when
// anything fails it only sets the queue's atomic rescan flag. FSEvents reports
// paths with symbolic links resolved; the root given here is resolved too.

namespace GYO::Engine::OS::Detail {

namespace {

constexpr FSEventStreamEventFlags kLost = kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped |
                                          kFSEventStreamEventFlagKernelDropped;

struct Context final {
    std::string root;
    std::shared_ptr<FileWatchQueue> queue;
};

void OnEvents(ConstFSEventStreamRef, void* info, const size_t count, void* paths, const FSEventStreamEventFlags flags[],
              const FSEventStreamEventId[]) noexcept {
    auto* context = static_cast<Context*>(info);
    try {
        const auto* const* names = static_cast<const char* const*>(paths);
        for (size_t i = 0; i < count; ++i) {
            const FSEventStreamEventFlags flag = flags[i];
            if ((flag & kLost) != 0) {
                context->queue->Rescan();
                continue;
            }
            if ((flag & kFSEventStreamEventFlagRootChanged) != 0) {
                context->queue->Fail(RefusedArgument(OSErrorCode::NotFound, "the watched root was moved or removed",
                                                     context->root.size()));
                continue;
            }
            const std::string_view name(names[i]);
            auto relative = RelativeTo(context->root, name);
            if (!relative) continue;
            std::error_code error;
            const std::filesystem::path absolute(names[i]);
            const bool exists = std::filesystem::exists(absolute, error) && !error;
            if ((flag & kFSEventStreamEventFlagItemIsDir) != 0) {
                if (exists && (flag & (kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRenamed)) != 0) {
                    ReportFilesUnder(std::filesystem::path(context->root), *relative, *context->queue);
                } else if (!exists) {
                    // A directory gone: its files are not reported one by one.
                    context->queue->Rescan();
                }
                continue;
            }
            if ((flag & kFSEventStreamEventFlagItemIsFile) == 0) continue;
            // One event can carry several item flags (created, modified, renamed,
            // removed) coalesced; what is on disk now decides.
            if (exists) {
                context->queue->Changed(std::move(*relative));
            } else {
                context->queue->Removed(std::move(*relative));
            }
        }
    } catch (...) {
        context->queue->Rescan();
    }
}

void Drained(void*) noexcept {}

class FSEventsRunner final : public FileWatchRunner {
public:
    FSEventsRunner(std::unique_ptr<Context> context, dispatch_queue_t dispatch, FSEventStreamRef stream)
        : context_(std::move(context)), dispatch_(dispatch), stream_(stream) {}

    ~FSEventsRunner() override {
        FSEventStreamStop(stream_);
        FSEventStreamInvalidate(stream_);
        FSEventStreamRelease(stream_);
        // A callback already on the queue runs before this returns; none runs after.
        dispatch_sync_f(dispatch_, nullptr, &Drained);
        dispatch_release(dispatch_);
    }

private:
    std::unique_ptr<Context> context_;
    dispatch_queue_t dispatch_;
    FSEventStreamRef stream_;
};

} // namespace

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(const std::string& root,
                                                                         std::shared_ptr<FileWatchQueue> queue) {
    auto context = std::make_unique<Context>(Context{root, std::move(queue)});
    CFStringRef path = CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(root.data()),
                                               static_cast<CFIndex>(root.size()), kCFStringEncodingUTF8, false);
    if (path == nullptr) {
        return Base::Err(RefusedArgument(OSErrorCode::InvalidEncoding, "the watched root has no CFString form", root.size()));
    }
    const void* values[] = {path};
    CFArrayRef paths = CFArrayCreate(kCFAllocatorDefault, values, 1, &kCFTypeArrayCallBacks);
    CFRelease(path);
    FSEventStreamContext streamContext{0, context.get(), nullptr, nullptr, nullptr};
    FSEventStreamRef stream = FSEventStreamCreate(
        kCFAllocatorDefault, &OnEvents, &streamContext, paths, kFSEventStreamEventIdSinceNow, 0.05,
        kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer | kFSEventStreamCreateFlagWatchRoot);
    CFRelease(paths);
    if (stream == nullptr) {
        return Base::Err(RefusedArgument(OSErrorCode::Unsupported, "FSEvents gave no stream for the watched root", root.size()));
    }
    dispatch_queue_t dispatch = dispatch_queue_create("gyo.os.file-watch", DISPATCH_QUEUE_SERIAL);
    FSEventStreamSetDispatchQueue(stream, dispatch);
    if (!FSEventStreamStart(stream)) {
        FSEventStreamInvalidate(stream);
        FSEventStreamRelease(stream);
        dispatch_release(dispatch);
        return Base::Err(RefusedArgument(OSErrorCode::Unsupported, "FSEvents did not start the stream", root.size()));
    }
    // FSEvents can deliver events of writes made just before the stream
    // started: flush them now and drop them, so (as the polling backend's
    // baseline) what the watch reports is what changed after Open returned.
    FSEventStreamFlushSync(stream);
    (void)context->queue->Take();
    std::unique_ptr<FileWatchRunner> runner = std::make_unique<FSEventsRunner>(std::move(context), dispatch, stream);
    return runner;
}

bool RootNeedsPolling(const std::string& root) noexcept {
    struct statfs status {};
    if (::statfs(root.c_str(), &status) != 0) return false;
    return MacFileSystemNeedsPolling((status.f_flags & MNT_LOCAL) != 0, status.f_fstypename);
}

} // namespace GYO::Engine::OS::Detail
