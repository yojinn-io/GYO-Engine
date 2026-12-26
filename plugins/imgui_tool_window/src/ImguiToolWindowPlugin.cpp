#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"

#include <optional>
#include <string>
#include <utility>

#include <imgui.h>

#include "engine/camera/Camera.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace GYO::Plugins::ImguiToolWindow {

namespace {

namespace C = Engine::Camera;
namespace O = Engine::Orchestration;
namespace T = Engine::Transform;
namespace W = Engine::Window;

using SystemResult = Engine::Base::Result<void, Kernel::KernelError>;

// The UI camera: its order (ImguiToolWindowOptions) and, once spawned, its entity.
struct UiCamera final {
    static constexpr bool kInSummary = false;
    std::int32_t order = 0;
    std::optional<Kernel::EntityId> entity;
};

SystemResult SpawnUiCamera(Kernel::ResMut<UiCamera> camera, Kernel::ResMut<WorldImgui::ImguiCamera> imgui,
                           Kernel::Spawn<Kernel::Bundle<C::Camera, C::Camera2d, C::CameraTarget, C::Projection,
                                                        C::ComputedCamera, C::CameraView, T::Transform,
                                                        T::GlobalTransform>>
                               spawn) {
    if (camera.Read().entity) return {};
    C::Camera settings;
    settings.order = camera.Read().order;
    const T::Transform at;
    auto id = spawn.New(settings, C::Camera2d{}, C::kMainTarget, C::Projection{C::OrthographicProjection::Default2d()},
                        C::ComputedCamera{}, C::CameraView{}, at, T::GlobalTransform{T::ToMatrix(at)});
    if (!id) return Engine::Base::Err(std::move(id).error());
    camera.Get().entity = *id;
    imgui.Get().camera = *id;
    return {};
}

void DrawPrompt(CloseGuard& guard) {
    const PromptText& text = guard.Text();
    // The title, and an id of its own (after ###, whatever the title): a tool's popup of the same title is another popup.
    // The buttons' ids too: two may say the same in another language.
    const std::string prompt = text.title + "###imgui_tool_window.ClosePrompt";
    if (guard.Asking() && !ImGui::IsPopupOpen(prompt.c_str())) ImGui::OpenPopup(prompt.c_str());
    if (!ImGui::BeginPopupModal(prompt.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted(guard.Message().c_str());
    // Godot's three (editor/editor_node.cpp): Save only when the tool saves on it.
    if (guard.SaveOffered()) {
        if (ImGui::Button((text.save + "###save").c_str())) guard.Answer(CloseAnswer::Save);
        ImGui::SameLine();
    }
    if (ImGui::Button((text.discard + "###discard").c_str())) guard.Answer(CloseAnswer::Discard);
    ImGui::SameLine();
    if (ImGui::Button((text.cancel + "###cancel").c_str())) guard.Answer(CloseAnswer::KeepEditing);
    // Answered here or by the tool.
    if (!guard.Asking()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

SystemResult ClosePrompt(Kernel::ResMut<CloseGuard> guard, Kernel::MessageReader<W::WindowCloseRequested> closes,
                         Kernel::ResMut<W::WindowRequest> request) {
    CloseGuard& g = guard.Get();
    if (!closes.Read().empty() && g.CloseRequested()) request.Get().close = true;
    DrawPrompt(g);
    if (g.TakeClosing()) request.Get().close = true;
    return {};
}

Kernel::SystemOptions MountedAt(std::string name, const std::string_view stage) {
    Kernel::SystemOptions system;
    system.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    system.mounts.push_back(std::move(mount));
    return system;
}

} // namespace

void ImguiToolWindowPlugin::Build(O::WorldSetup& setup) {
    const ImguiToolWindowOptions* given = setup.Options<ImguiToolWindowOptions>();
    const ImguiToolWindowOptions options = given != nullptr ? *given : ImguiToolWindowOptions{};
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<UiCamera>({.name = "imgui_tool_window.UiCamera"});
    r.Resource<DialogTags>({.name = "imgui_tool_window.DialogTags"});
    r.Resource<CloseGuard>({.name = "imgui_tool_window.CloseGuard"});
    r.AddSystem<&SpawnUiCamera>(MountedAt("imgui_tool_window.SpawnUiCamera", O::DefaultSchedules::first));
    r.AddSystem<&ClosePrompt>(MountedAt(std::string(ClosePromptSystem::kName), O::DefaultSchedules::update));
    setup.Prepare([options](Kernel::World& world) -> Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(UiCamera{options.uiCameraOrder, std::nullopt});
        if (world.Resource<DialogTags>() == nullptr) world.SetResource(DialogTags{});
        CloseGuard guard;
        if (!options.closeMessage.empty()) guard.SetMessage(options.closeMessage);
        world.SetResource(std::move(guard));
        // Only ClosePrompt closes the window (window's Prepare, which sets this from WindowSettings, runs first).
        if (auto* request = world.ResourceMut<W::WindowRequest>()) request->closeWhenRequested = false;
        return {};
    });
}

} // namespace GYO::Plugins::ImguiToolWindow
