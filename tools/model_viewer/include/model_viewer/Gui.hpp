#pragma once

#include "engine/orchestration/Product.hpp"

#include <string>

namespace model_viewer {

// The viewer's Product (imgui_tool_window's DescribeToolProduct): the document World with world_imgui, the viewer's
// Systems, and a preview camera drawing the model shown (a Mesh3d per mesh, posed by a SkinPose) into a render target
// the panel shows; the render World with imgui_render and mesh_render. windowed adds sdl_window and sdl_gpu; without
// them the Product runs headless (the GUI test). The sounds play through the Product's mixer when one is there
// (sdl_audio, carried by the executable). contentRoot: the folder the files are under, or empty (chosen in the window);
// file: a document (.json) or a model (.fbx) under it to open, or empty; UTF-8.
[[nodiscard]] GYO::Engine::Orchestration::ProductDescription DescribeViewer(const std::string& contentRoot,
                                                                            const std::string& file, bool windowed);

// Opens the window and runs until it closes. The process exit code: 0 closed, 1 the Product did not start or a frame
// failed.
[[nodiscard]] int RunViewerWindow(const std::string& contentRoot, const std::string& file);

} // namespace model_viewer
