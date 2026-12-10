#include "plugins/tool_shell/ToolProduct.hpp"

#include <string>
#include <utility>

#include "engine/window/Window.hpp"
#include "plugins/tool_shell/ToolShellPlugin.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace GYO::Plugins::ToolShell {

namespace O = Engine::Orchestration;

O::ProductDescription DescribeToolProduct(const ToolProductOptions& options) {
    const auto append = [](std::vector<std::string>& units, const std::vector<std::string>& more) {
        units.insert(units.end(), more.begin(), more.end());
    };
    O::WorldDescription document;
    document.name = std::string(kDocumentWorld);
    document.units = {"entity_ids", "world_time", "transform", "camera",      "input",
                      "window",     "window_camera", "world_render", "world_imgui", "tool_shell"};
    append(document.units, options.documentUnits);
    append(document.units, options.documentBackend);
    WorldImgui::WorldImguiOptions imgui;
    imgui.settingsApplication = options.settingsApplication;
    document.options.Set(std::move(imgui));
    ToolShellOptions shell;
    shell.closeMessage = options.closeMessage;
    document.options.Set(std::move(shell));
    document.build = options.documentBuild;

    O::WorldDescription render;
    render.name = std::string(kRenderWorld);
    render.extractFrom = std::string(kDocumentWorld);
    render.units = {"entity_ids", "render_world", "camera_render", "imgui_render"};
    append(render.units, options.renderUnits);
    append(render.units, options.renderBackend);
    render.build = options.renderBuild;

    O::ProductDescription description;
    description.name = options.name;
    Engine::Window::WindowSettings settings;
    settings.title = options.title;
    settings.size = options.size;
    description.options.Set(settings);
    description.worlds.push_back(std::move(document));
    description.worlds.push_back(std::move(render));
    return description;
}

} // namespace GYO::Plugins::ToolShell
