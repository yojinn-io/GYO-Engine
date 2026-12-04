#include "FileDialogLauncher.hpp"

#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <SDL3/SDL_error.h>

namespace GYO::Plugins::SDLWindow {

namespace Win = Engine::Window;

// The answers of file dialogs, shared by FileDialogs and every request SDL still holds: an answer that arrives after
// the window is gone lands here and is freed with the last request. Each answer travels as a list node made before SDL
// has the request, so a callback only splices it in (master's PathDialogMailbox).
struct FileDialogMailbox final {
    std::mutex mutex;
    std::list<Win::FileDialogResult> answers;
};

namespace {

// One request from the Show call until its last callback. It keeps the filter and location strings SDL points into
// alive until then.
struct PendingDialog final {
    std::shared_ptr<FileDialogMailbox> mailbox;
    Win::ShowFileDialog request;
    std::vector<SDL_DialogFileFilter> filters;
    // Two nodes: a Failed answer may be followed by one more. SDL 3.4 on Windows answers Failed when its modern
    // dialog cannot start, then falls back to the legacy dialog, which answers again with the player's choice
    // (src/dialog/windows/SDL_windowsdialog.c).
    std::list<Win::FileDialogResult> answers;
};

// The requests SDL holds, by key; SDL gets the key, not the request. A request leaves on its first answer that is not
// Failed, or on its second answer; a later callback finds nothing and returns. Never destroyed, so a callback that
// arrives after the window, or during static destruction, finds it.
struct PendingDialogs final {
    std::mutex mutex;
    std::uintptr_t nextKey = 1;
    std::unordered_map<std::uintptr_t, std::unique_ptr<PendingDialog>> requests;
};

PendingDialogs& Registry() {
    static auto* const pending = new PendingDialogs();
    return *pending;
}

// SDL's dialog callback: any thread, maybe before the Show call returns, maybe after the window is gone, maybe twice
// for one request. What SDL handed back decides the outcome: no list (NULL) is a failure, with SDL's text; an empty
// list, or one empty path (zenity's cancel), is a cancel; otherwise the first path is the choice. It never asserts
// (an assertion handler may throw, which would terminate here). Lock order: the registry, then a mailbox.
void SDLCALL OnDialogClosed(void* userdata, const char* const* files, int) noexcept {
    PendingDialogs& registry = Registry();
    const std::lock_guard registryLock(registry.mutex);
    const auto found = registry.requests.find(reinterpret_cast<std::uintptr_t>(userdata));
    if (found == registry.requests.end()) return;  // answered for good already
    PendingDialog& pending = *found->second;
    std::list<Win::FileDialogResult> node;
    node.splice(node.end(), pending.answers, pending.answers.begin());
    Win::FileDialogResult& answer = node.front();
    try {
        if (files == nullptr) {
            answer.outcome = Win::FileDialogOutcome::Failed;
            answer.error = SDL_GetError();
        } else if (files[0] == nullptr || files[0][0] == '\0') {
            answer.outcome = Win::FileDialogOutcome::Cancelled;
        } else {
            answer.outcome = Win::FileDialogOutcome::Chosen;
            answer.path = files[0];
        }
    } catch (const std::bad_alloc&) {
        // The text could not be kept: still an answer, without it.
        answer.outcome = Win::FileDialogOutcome::Failed;
        answer.path.clear();
        answer.error.clear();
    }
    const bool last = answer.outcome != Win::FileDialogOutcome::Failed || pending.answers.empty();
    {
        FileDialogMailbox& mailbox = *pending.mailbox;
        const std::lock_guard mailboxLock(mailbox.mutex);
        mailbox.answers.splice(mailbox.answers.end(), node);
    }
    if (last) registry.requests.erase(found);
}
static_assert(noexcept(OnDialogClosed(nullptr, nullptr, 0)), "the dialog callback must not let an exception cross SDL's stack");

void ShowWithSDL(Adapter::FileDialogCallback callback, void* userdata, SDL_Window* window,
                  const Win::FileDialogKind kind, const SDL_DialogFileFilter* filters, const int filterCount,
                  const char* defaultLocation) noexcept {
    switch (kind) {
    case Win::FileDialogKind::OpenFile:
        SDL_ShowOpenFileDialog(callback, userdata, window, filters, filterCount, defaultLocation, false);
        return;
    case Win::FileDialogKind::SaveFile:
        SDL_ShowSaveFileDialog(callback, userdata, window, filters, filterCount, defaultLocation);
        return;
    case Win::FileDialogKind::OpenFolder:
        SDL_ShowOpenFolderDialog(callback, userdata, window, defaultLocation, false);
        return;
    }
    // Not a kind: answered as a failure, never shown.
    callback(userdata, nullptr, -1);
}

} // namespace

namespace Adapter {

FileDialogLauncher SDLFileDialogLauncher() noexcept { return FileDialogLauncher{&ShowWithSDL}; }

void ShowFileDialogWith(FileDialogs& dialogs, Win::ShowFileDialog request, SDL_Window* window,
                        const FileDialogLauncher& launcher) {
    auto pending = std::make_unique<PendingDialog>();
    pending->mailbox = dialogs.Mailbox();
    pending->request = std::move(request);
    pending->answers.push_back(Win::FileDialogResult{.tag = pending->request.tag});
    pending->answers.push_back(Win::FileDialogResult{.tag = pending->request.tag});
    if (pending->request.kind != Win::FileDialogKind::OpenFolder) {
        for (const Win::FileDialogFilter& filter : pending->request.filters) {
            pending->filters.push_back({filter.name.c_str(), filter.pattern.c_str()});
        }
    }
    const std::string& location = pending->request.defaultLocation;
    const char* defaultLocation = location.empty() ? nullptr : location.c_str();
    const SDL_DialogFileFilter* filters = pending->filters.empty() ? nullptr : pending->filters.data();
    const int filterCount = static_cast<int>(pending->filters.size());
    const Win::FileDialogKind kind = pending->request.kind;
    std::uintptr_t key = 0;
    {
        PendingDialogs& registry = Registry();
        const std::lock_guard lock(registry.mutex);
        key = registry.nextKey++;
        registry.requests.emplace(key, std::move(pending));  // the last step that may throw
    }
    // From here SDL has the request until OnDialogClosed takes it out, which may happen before show returns and on
    // another thread: nothing above is touched again.
    launcher.show(&OnDialogClosed, reinterpret_cast<void*>(key), window, kind, filters, filterCount, defaultLocation);
}

} // namespace Adapter

FileDialogs::FileDialogs() : mailbox_(std::make_shared<FileDialogMailbox>()) {}

FileDialogs::~FileDialogs() = default;

void FileDialogs::Show(Win::ShowFileDialog request, SDL::NativeWindow* window) {
    Adapter::ShowFileDialogWith(*this, std::move(request), reinterpret_cast<SDL_Window*>(window),
                                Adapter::SDLFileDialogLauncher());
}

std::vector<Win::FileDialogResult> FileDialogs::Take(const Engine::Time::TimePoint now) {
    std::list<Win::FileDialogResult> arrived;
    {
        const std::lock_guard lock(mailbox_->mutex);
        arrived.splice(arrived.end(), mailbox_->answers);
    }
    std::vector<Win::FileDialogResult> answers;
    answers.reserve(arrived.size());
    for (Win::FileDialogResult& answer : arrived) {
        answer.time = now;
        answers.push_back(std::move(answer));
    }
    return answers;
}

} // namespace GYO::Plugins::SDLWindow
