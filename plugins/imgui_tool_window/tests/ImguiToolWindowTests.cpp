// imgui_tool_window: the file dialogs' books, and the plugin in a tool's Product without a backend.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "plugins/imgui_render/ImguiRenderPlugin.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ReplacePrompt.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace GYO::Plugins::ImguiToolWindow {
namespace {

namespace C = Engine::Camera;
namespace K = Kernel;
namespace O = Engine::Orchestration;
namespace R = Engine::Render;
namespace RW = Engine::RenderWorld;
namespace T = Engine::Transform;
namespace W = Engine::Window;

enum class Purpose : std::uint8_t { Open, Save };

// Dear ImGui's font atlas, the first texture it hands to imgui_render.
constexpr std::uint64_t kAtlasTexture = 1;

W::FileDialogResult Result(const std::uint64_t tag, const W::FileDialogOutcome outcome, std::string path = {}) {
    W::FileDialogResult result;
    result.tag = tag;
    result.outcome = outcome;
    result.path = std::move(path);
    return result;
}

// Between the Product's Systems and the cases (a System is a plain function).
struct Observed final {
    int closesToSend = 0;
    int uiPasses = 0;               // the last frame's 2D passes with Dear ImGui's atlas
    std::size_t uiVertices = 0;     // their vertices
    std::vector<K::EntityId> spawned; // what a tool's System spawned in the first frame
};
Observed observed;

K::SystemResult SendClose(K::MessageWriter<W::WindowCloseRequested> close) {
    for (; observed.closesToSend > 0; --observed.closesToSend) close.Send(W::WindowCloseRequested{});
    return {};
}

// A tool that spawns its own entities from the first frame on, as a preview's meshes are.
K::SystemResult SpawnTwo(K::Spawn<K::Bundle<T::Transform>> spawn) {
    if (!observed.spawned.empty()) return {};
    for (int i = 0; i < 2; ++i) {
        auto id = spawn.New(T::Transform{});
        if (!id) return Engine::Base::Err(std::move(id).error());
        observed.spawned.push_back(*id);
    }
    return {};
}

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<ImguiRender::ImguiTextures> mapped) {
    observed.uiVertices = 0;
    observed.uiPasses = 0;
    const std::optional<R::TextureId> atlas = mapped->Find(kAtlasTexture);
    for (const R::RenderPass& any : commands->passes) {
        const auto* pass = std::get_if<R::Pass2D>(&any);
        if (pass == nullptr || !atlas) continue;
        if (std::none_of(pass->draws.begin(), pass->draws.end(), [&](const R::Draw2D& d) { return d.texture == *atlas; })) {
            continue;
        }
        ++observed.uiPasses;
        observed.uiVertices += pass->vertices.size();
    }
    return {};
}

K::SystemOptions At(std::string name, const std::string_view stage, std::vector<K::OrderTarget> before = {}) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    mount.before = std::move(before);
    options.mounts.push_back(std::move(mount));
    return options;
}

std::unique_ptr<O::Product> Make(const std::string& closeMessage = {}) {
    observed = Observed{};
    ToolProductOptions options;
    options.name = "imgui_tool_window_test";
    options.title = "imgui_tool_window test";
    options.closeMessage = closeMessage;
    options.documentBuild = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&SendClose>(At("TestSendClose", O::DefaultSchedules::preUpdate, {W::WindowSet{}}));
        setup.Registrar().AddSystem<&SpawnTwo>(At("TestSpawnTwo", O::DefaultSchedules::first));
    };
    options.renderBuild = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    };
    auto built = O::Product::Build(DescribeToolProduct(options), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    std::unique_ptr<O::Product> product = std::move(built).value();
    // The window's size, as window_camera brings a backend's WindowResized.
    product->World(kDocumentWorld).GetWorld().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget,
                                                                                       C::TargetSize{{900, 600}, 1.0F});
    return product;
}

// A Programmer Error in a frame (one of Dear ImGui's assertions included) fails the case.
void Frames(O::Product& product, const int count) {
    for (int i = 0; i < count; ++i) {
        std::optional<std::string> asserted;
        {
            Test::ScopedAssertionHandler scope;
            try {
                auto ran = product.RunFrame();
                REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
            } catch (const Engine::Base::AssertionFailure& failure) {
                asserted = failure.expression;
            }
        }
        if (asserted) {
            std::fprintf(stderr, "a Programmer Error in the frame: %s\n", asserted->c_str());
            std::fflush(stderr);
            FAIL("a Programmer Error in the frame: " << *asserted);
        }
    }
}

K::World& Document(O::Product& product) { return product.World(kDocumentWorld).GetWorld(); }
bool Closing(O::Product& product) { return Document(product).Resource<W::WindowRequest>()->close; }
CloseGuard& Guard(O::Product& product) { return *Document(product).ResourceMut<CloseGuard>(); }

} // namespace

TEST_CASE("A dialog's answer goes back to the sender that asked, and only its latest request's") {
    DialogTags tags;
    DialogBook<Purpose> a;
    DialogBook<Purpose> b;
    W::ShowFileDialog openRequest;
    openRequest.kind = W::FileDialogKind::OpenFile;
    const W::ShowFileDialog first = a.Ask(tags, Purpose::Open, openRequest);
    CHECK(first.kind == W::FileDialogKind::OpenFile);
    const W::ShowFileDialog other = b.Ask(tags, Purpose::Save, {});
    CHECK(other.tag != first.tag);

    // Each book takes its own answer only, whichever comes first.
    CHECK_FALSE(a.Take(Result(other.tag, W::FileDialogOutcome::Chosen, "b.json")));
    CHECK(a.Waiting());
    const auto toB = b.Take(Result(other.tag, W::FileDialogOutcome::Chosen, "b.json"));
    REQUIRE(toB);
    CHECK(toB->purpose == Purpose::Save);
    CHECK(toB->path == "b.json");
    CHECK_FALSE(b.Waiting());

    // A request asked again gives the first up.
    const W::ShowFileDialog second = a.Ask(tags, Purpose::Save, {});
    CHECK_FALSE(a.Take(Result(first.tag, W::FileDialogOutcome::Chosen, "old.wav")));
    CHECK(a.Waiting());
    const auto chosen = a.Take(Result(second.tag, W::FileDialogOutcome::Chosen, "new.json"));
    REQUIRE(chosen);
    CHECK(chosen->purpose == Purpose::Save);
    CHECK(chosen->path == "new.json");
    CHECK_FALSE(a.Waiting());
    // Nothing more comes for an answered request.
    CHECK_FALSE(a.Take(Result(second.tag, W::FileDialogOutcome::Chosen, "again.json")));

    // Cancelled ends the request; after StopWaiting the answer is dropped.
    const W::ShowFileDialog cancelled = a.Ask(tags, Purpose::Open, {});
    const auto none = a.Take(Result(cancelled.tag, W::FileDialogOutcome::Cancelled));
    REQUIRE(none);
    CHECK(none->outcome == W::FileDialogOutcome::Cancelled);
    CHECK_FALSE(a.Waiting());
    const W::ShowFileDialog dropped = a.Ask(tags, Purpose::Open, {});
    a.StopWaiting();
    CHECK_FALSE(a.Take(Result(dropped.tag, W::FileDialogOutcome::Chosen, "late.wav")));
}

TEST_CASE("After a failed dialog nothing waits, and a fallback dialog's answer still counts once") {
    DialogTags tags;
    DialogBook<Purpose> book;
    const W::ShowFileDialog request = book.Ask(tags, Purpose::Open, {});
    const auto failed = book.Take(Result(request.tag, W::FileDialogOutcome::Failed));
    REQUIRE(failed);
    CHECK(failed->outcome == W::FileDialogOutcome::Failed);
    // When no other answer comes (most backends), the tool is not left waiting.
    CHECK_FALSE(book.Waiting());
    // When one does (sdl_window's fallback on Windows), it is the request's.
    const auto chosen = book.Take(Result(request.tag, W::FileDialogOutcome::Chosen, "picked.wav"));
    REQUIRE(chosen);
    CHECK(chosen->purpose == Purpose::Open);
    CHECK(chosen->path == "picked.wav");
    CHECK_FALSE(book.Take(Result(request.tag, W::FileDialogOutcome::Chosen, "third.wav")));
    // Two failures end it too.
    const W::ShowFileDialog again = book.Ask(tags, Purpose::Save, {});
    CHECK(book.Take(Result(again.tag, W::FileDialogOutcome::Failed)));
    CHECK(book.Take(Result(again.tag, W::FileDialogOutcome::Failed)));
    CHECK_FALSE(book.Take(Result(again.tag, W::FileDialogOutcome::Chosen, "late.wav")));
}

TEST_CASE("A tool waits for its dialog until the operator stops it") {
    ImGuiContext* before = ImGui::GetCurrentContext();
    ImGuiContext* context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {900, 600};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    DialogTags tags;
    DialogBook<Purpose> book;
    static_cast<void>(book.Ask(tags, Purpose::Open, {}));
    const auto stopped = [&](const bool pressed) {
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, pressed);
        ImGui::NewFrame();
        ImGui::Begin("tool");
        const bool stop = DrawDialogWaiting(book, "w", "s");
        const ImVec2 button = ImGui::GetItemRectMin();
        ImGui::End();
        ImGui::EndFrame();
        io.AddMousePosEvent(button.x + 2, button.y + 2);
        return stop;
    };
    for (int frame = 0; frame < 3; ++frame) CHECK_FALSE(stopped(false));
    CHECK_FALSE(stopped(true));
    CHECK(book.Waiting());
    CHECK(stopped(false));
    CHECK_FALSE(book.Waiting());
    ImGui::DestroyContext(context);
    ImGui::SetCurrentContext(before);
}

TEST_CASE("With unsaved changes a close request asks; the window closes on the answer that discards") {
    auto product = Make("The map is not saved.");
    Frames(*product, 2);
    CHECK(Guard(*product).Message() == "The map is not saved.");

    SUBCASE("nothing unsaved: the window closes") {
        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("unsaved: asked, kept, asked again, closed") {
        Guard(*product).SetUnsaved(true);
        Frames(*product, 1);
        const std::size_t before = observed.uiVertices;
        observed.closesToSend = 1;
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
        CHECK(Guard(*product).Asking());
        // The prompt is drawn.
        CHECK(observed.uiVertices > before);

        Guard(*product).Answer(CloseAnswer::KeepEditing);
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
        CHECK_FALSE(Guard(*product).Asking());
        CHECK(observed.uiVertices == before);

        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Guard(*product).Asking());
        CHECK_FALSE(Closing(*product));
        Guard(*product).Answer(CloseAnswer::Discard);
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("kept, then saved: the next request closes") {
        Guard(*product).SetUnsaved(true);
        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Guard(*product).Asking());
        Guard(*product).Answer(CloseAnswer::KeepEditing);
        Guard(*product).SetUnsaved(false);
        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("saved while the prompt is up: the next request closes and the prompt goes") {
        Guard(*product).SetUnsaved(true);
        observed.closesToSend = 1;
        Frames(*product, 2);
        REQUIRE(Guard(*product).Asking());
        Guard(*product).SetUnsaved(false);
        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
        CHECK_FALSE(Guard(*product).Asking());
    }
}

TEST_CASE("An answer nobody asked for closes nothing") {
    CloseGuard guard;
    guard.SetUnsaved(true);
    guard.Answer(CloseAnswer::Discard);
    CHECK_FALSE(guard.TakeClosing());
    CHECK_FALSE(guard.CloseRequested());
    guard.Answer(CloseAnswer::Discard);
    CHECK(guard.TakeClosing());
    CHECK_FALSE(guard.TakeClosing());
}

TEST_CASE("The UI camera comes from the allotter, beside the tool's own entities, and Dear ImGui draws on it") {
    auto product = Make();
    Frames(*product, 3);
    const auto camera = Document(*product).Resource<WorldImgui::ImguiCamera>()->camera;
    REQUIRE(camera);
    REQUIRE(observed.spawned.size() == 2);
    CHECK(std::find(observed.spawned.begin(), observed.spawned.end(), *camera) == observed.spawned.end());
    REQUIRE(Document(*product).Get<C::Camera>(*camera) != nullptr);
    CHECK(Document(*product).Get<C::Camera>(*camera)->order == ImguiToolWindowOptions{}.uiCameraOrder);
    CHECK(Document(*product).Get<C::Camera2d>(*camera) != nullptr);
    // Something to draw: the prompt.
    Guard(*product).SetUnsaved(true);
    observed.closesToSend = 1;
    // Dear ImGui hides an auto-resized window in its first frame while it measures it.
    Frames(*product, 2);
    CHECK(observed.uiPasses == 1);
    // Spawned once.
    Frames(*product, 2);
    CHECK(Document(*product).Resource<WorldImgui::ImguiCamera>()->camera == camera);
}


TEST_CASE("Before a replacement with unsaved changes the tool waits for the answer: Don't Save goes on, Cancel does not") {
    CloseGuard guard;
    CHECK_MESSAGE(guard.ReplaceRequested(), "nothing unsaved: the replacement goes on at once");
    guard.SetUnsaved(true);
    CHECK_MESSAGE(!guard.ReplaceRequested(), "[tools-window-replace-asks] a replacement with unsaved changes did not ask");
    CHECK(guard.Asking());
    CHECK(guard.AskingBeforeReplace());
    CHECK_FALSE(guard.TakeReplace());
    guard.Answer(CloseAnswer::KeepEditing);
    CHECK_FALSE(guard.Asking());
    CHECK_FALSE(guard.TakeReplace());

    CHECK_FALSE(guard.ReplaceRequested());
    guard.Answer(CloseAnswer::Discard);
    CHECK(guard.TakeReplace());
    CHECK_FALSE(guard.TakeReplace());
    CHECK_FALSE_MESSAGE(guard.TakeClosing(), "a replacement's answer closed the window");
}

TEST_CASE("The Save answer goes on only when the save succeeded") {
    CloseGuard guard;
    guard.OfferSave(true);
    guard.SetUnsaved(true);
    SUBCASE("before a replacement") {
        CHECK_FALSE(guard.ReplaceRequested());
        guard.Answer(CloseAnswer::Save);
        CHECK(guard.Saving());
        CHECK(guard.TakeSaveRequest());
        CHECK_FALSE_MESSAGE(guard.TakeSaveRequest(), "one Save answer asked the tool to save twice");
        guard.SaveDone(false);
        CHECK_FALSE_MESSAGE(guard.TakeReplace(), "[tools-window-save-failed-stays] a failed save went on with the replacement");
        CHECK_FALSE(guard.Asking());
        CHECK_FALSE(guard.ReplaceRequested());
        guard.Answer(CloseAnswer::Save);
        REQUIRE(guard.TakeSaveRequest());
        guard.SaveDone(true);
        CHECK(guard.TakeReplace());
    }
    SUBCASE("before the window closes") {
        CHECK_FALSE(guard.CloseRequested());
        guard.Answer(CloseAnswer::Save);
        REQUIRE(guard.TakeSaveRequest());
        guard.SaveDone(false);
        CHECK_FALSE_MESSAGE(guard.TakeClosing(), "[tools-window-save-failed-stays] a failed save closed the window");
        CHECK_FALSE(guard.CloseRequested());
        guard.Answer(CloseAnswer::Save);
        REQUIRE(guard.TakeSaveRequest());
        guard.SaveDone(true);
        CHECK(guard.TakeClosing());
        CHECK_FALSE(guard.TakeReplace());
    }
}

TEST_CASE("A prompt that is up speaks the language the tool changes to") {
    auto product = Make("");
    Frames(*product, 2); // the prompt goes to the middle of a view whose size is known
    Guard(*product).SetUnsaved(true);
    Guard(*product).OfferSave(true);
    CHECK_FALSE(Guard(*product).ReplaceRequested());
    // Each of the texts, longer than it was; two buttons may say the same.
    PromptText text{"m", "t", "b", "b", "b"};
    const auto drawn = [&] {
        Guard(*product).SetText(text);
        Frames(*product, 3);
        CHECK(Guard(*product).Asking());
        return observed.uiVertices;
    };
    std::size_t before = drawn();
    for (std::string PromptText::* one :
         {&PromptText::message, &PromptText::save, &PromptText::discard, &PromptText::cancel, &PromptText::title}) {
        text.*one += "longer";
        const std::size_t after = drawn();
        CHECK_MESSAGE(after > before, "[tools-window-prompt-text] a longer text was not drawn");
        before = after;
    }
}

TEST_CASE("Save is no answer for a tool that does not offer it") {
    CloseGuard guard;
    guard.SetUnsaved(true);
    CHECK_FALSE(guard.CloseRequested());
    guard.Answer(CloseAnswer::Save);
    CHECK_MESSAGE(guard.Asking(), "[tools-window-save-not-offered] Save was taken from a tool that does not save on it");
    CHECK_FALSE(guard.TakeSaveRequest());
}

TEST_CASE("ReplacePrompt gives the replacement back at once, or once the prompt's answer lets it go on") {
    // The tool's own request: a new document, or one to open.
    struct New final {
        bool operator==(const New&) const = default;
    };
    using Request = std::variant<New, std::string>;
    CloseGuard guard;
    ReplacePrompt<Request> prompt;
    prompt.Begin(guard, false);
    CHECK(guard.SaveOffered());
    CHECK_MESSAGE(prompt.Ask(guard, Request{std::string("a")}) == Request{std::string("a")},
                  "nothing unsaved: the replacement is done at once");
    const auto saveNever = []() -> std::optional<bool> {
        FAIL("nothing asked to save");
        return false;
    };
    CHECK_FALSE(prompt.Turn(guard, saveNever));

    prompt.Begin(guard, true);
    CHECK_FALSE_MESSAGE(prompt.Ask(guard, Request{std::string("a")}),
                        "[tools-window-prompt-replace-at-once] unsaved changes were replaced without asking");
    CHECK(guard.AskingBeforeReplace());
    CHECK_MESSAGE(!prompt.Ask(guard, Request{New{}}), "a second request while the prompt is up waits too");
    CHECK_FALSE(prompt.Turn(guard, saveNever));
    guard.Answer(CloseAnswer::Discard);
    CHECK_MESSAGE(prompt.Turn(guard, saveNever) == Request{New{}}, "the last request asked for goes on once Don't Save");
    CHECK_FALSE_MESSAGE(prompt.Turn(guard, saveNever), "a replacement went on twice");
    prompt.End(guard, false);
    CHECK_FALSE(guard.Unsaved());
}

TEST_CASE("ReplacePrompt's Save goes on only once the tool saved, through its save as when it opens one") {
    using Request = std::string;
    CloseGuard guard;
    ReplacePrompt<Request> prompt;
    prompt.Begin(guard, true);
    REQUIRE_FALSE(prompt.Ask(guard, "b"));
    guard.Answer(CloseAnswer::Save);
    SUBCASE("saved at once") {
        int saves = 0;
        CHECK(prompt.Turn(guard, [&]() -> std::optional<bool> { return ++saves == 1; }) == "b");
        CHECK(saves == 1);
    }
    SUBCASE("a save that fails") {
        CHECK_FALSE(prompt.Turn(guard, []() -> std::optional<bool> { return false; }));
        CHECK_FALSE(guard.Asking());
        CHECK_FALSE(prompt.Turn(guard, []() -> std::optional<bool> { return true; }));
    }
    SUBCASE("through the tool's save as") {
        CHECK_FALSE(prompt.Turn(guard, []() -> std::optional<bool> { return std::nullopt; }));
        CHECK(guard.Saving());
        CHECK_FALSE_MESSAGE(prompt.Turn(guard, []() -> std::optional<bool> { return true; }), "the save was asked twice");
        SUBCASE("chosen and saved") {
            prompt.SaveAsAnswered(guard, true);
            CHECK_MESSAGE(prompt.Turn(guard, []() -> std::optional<bool> { return true; }) == "b",
                          "[tools-window-prompt-save-as-ignored] the save as the prompt opened did not let it go on");
        }
        SUBCASE("cancelled") {
            prompt.SaveAsAnswered(guard, false);
            CHECK_FALSE(guard.Saving());
            CHECK_FALSE(prompt.Turn(guard, []() -> std::optional<bool> { return true; }));
            // The next Save through the save as is the prompt's again.
            REQUIRE_FALSE(prompt.Ask(guard, "c"));
            guard.Answer(CloseAnswer::Save);
            CHECK_FALSE(prompt.Turn(guard, []() -> std::optional<bool> { return std::nullopt; }));
            prompt.SaveAsAnswered(guard, true);
            CHECK(prompt.Turn(guard, []() -> std::optional<bool> { return true; }) == "c");
        }
    }
}

TEST_CASE("A replacement's prompt is drawn like the close prompt") {
    auto product = Make("The map is not saved.");
    Frames(*product, 2);
    const std::size_t before = observed.uiVertices;
    Guard(*product).SetUnsaved(true);
    CHECK_FALSE(Guard(*product).ReplaceRequested());
    Frames(*product, 2);
    CHECK(Guard(*product).AskingBeforeReplace());
    CHECK(observed.uiVertices > before);
    Guard(*product).Answer(CloseAnswer::Discard);
    Frames(*product, 1);
    CHECK(Guard(*product).TakeReplace());
    CHECK_FALSE(Closing(*product));
}

} // namespace GYO::Plugins::ImguiToolWindow
