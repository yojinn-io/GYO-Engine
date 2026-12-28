// The preview: a camera on a render target the size of the canvas panel, and a world_ui root showing a copy of the
// document (ui_render draws it). The copy is the document with its fonts added to UiText under their paths and its
// images added to the AssetStore, each image element naming its picture by the Handle's id; the document itself is
// not changed. A picture that is not read (no file chosen, not found, not a PNG) is drawn as a substitute, so the
// author sees where it goes; a font that is not read leaves its texts undrawn (UiText lays out no text in a font it
// does not have). Neither stops the document from being saved.
#include "gui/EditorState.hpp"

#include "ElementTree.hpp"
#include "FileAccess.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/text/FontData.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ui_editor::gui {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace Image = GYO::Engine::Image;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Text = GYO::Engine::Text;
namespace Ui = GYO::Engine::Ui;
namespace WorldAsset = GYO::Engine::WorldAsset;

constexpr R::Color8 kBackground{30, 32, 38, 255};
constexpr std::size_t kActionsKept = 8;

// The image elements of elements and below them (templates included), to visit with the canvas's id.
template <class Elements, class Visit>
void ForEachImage(Elements& elements, Visit&& visit) {
    for (auto& element : elements) {
        if (element.type == Ui::UiElementType::Image) visit(element);
        ForEachImage(element.itemTemplate, visit);
        ForEachImage(element.children, visit);
    }
}

// The substitute's key in the AssetStore: not a path (an absolute path starts with '/' or a drive).
constexpr std::string_view kSubstituteKey = "ui_editor:substitute";

// The picture of an image whose file is not read: a magenta and black checker of 2 by 2 (the colour engines draw for
// a missing texture), on 8 by 8 pixels so the sampler keeps its squares.
Image::ImageData SubstitutePicture() {
    constexpr std::uint32_t kSide = 8;
    std::vector<std::uint8_t> pixels;
    pixels.reserve(std::size_t{kSide} * kSide * Image::ImageData::kBytesPerPixel);
    for (std::uint32_t y = 0; y < kSide; ++y) {
        for (std::uint32_t x = 0; x < kSide; ++x) {
            const bool magenta = ((x / (kSide / 2)) + (y / (kSide / 2))) % 2 == 0;
            pixels.insert(pixels.end(), {magenta ? std::uint8_t{255} : std::uint8_t{0}, std::uint8_t{0},
                                         magenta ? std::uint8_t{255} : std::uint8_t{0}, std::uint8_t{255}});
        }
    }
    return {kSide, kSide, Image::ColorSpace::Srgb, std::move(pixels)};
}

// A PNG file's picture added to the AssetStore, or why it is not.
struct Picture final {
    std::optional<Asset::Handle<Image::ImageData>> handle;
    std::string why;
};

Picture AddPicture(const std::string& path, const WorldAsset::AssetRequests& requests) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return {std::nullopt, Base::Describe(bytes.error())};
    const Image::PngLoader loader;
    // A loader called directly: the id is only for its messages, the file name for the references it declares.
    const std::size_t slash = path.find_last_of('/');
    Asset::LoadContext context(Asset::AssetId("ui_editor.image"), slash == std::string::npos ? path : path.substr(slash + 1),
                               bytes->size());
    auto image = loader.Load(*bytes, Image::PngSettings{}, context);
    if (!image) return {std::nullopt, "not a PNG: " + Base::Describe(image.error())};
    // Under the file's absolute path (the document's paths are absolute): the same file is the same item, and reading
    // it again replaces its value.
    auto handle = requests.Add<Image::ImageData>(path, std::move(image).value());
    // A refused Add (the store closed, the key taken by another type) put nothing in.
    if (!handle) return {std::nullopt, "not added to the AssetStore: " + Base::Describe(handle.error())};
    return {std::move(handle).value(), {}};
}

// The copy of the document the preview shows: each font file added to text under its path (as the document names it),
// each picture added to the AssetStore and named by its Handle's id. A file that is a broken reference or not found
// (FileChecks) is not read; one that cannot be read is a problem. An image whose picture is not read names the
// substitute.
void BuildPreview(const EditorState& state, PreviewEntities& preview, const WorldAsset::AssetRequests& requests,
                  Ui::UiText& text) {
    const Editor& editor = *state.editor;
    const auto& missing = state.files.missing;
    UiDocument copy = editor.Document();
    preview.problems.clear();
    const auto failed = [&](const std::string& path, std::string why) {
        auto [entry, added] = preview.failed.emplace(path, std::move(why));
        static_cast<void>(added);
        preview.problems.push_back(path + ": " + entry->second);
    };
    for (const auto& [alias, path] : copy.fonts) {
        if (editor.Broken().ReasonOf(PathField::OfFont(alias)) != nullptr || text.HasFont(path)) continue;
        if (const auto known = preview.failed.find(path); known != preview.failed.end()) {
            preview.problems.push_back(path + ": " + known->second);
            continue;
        }
        if (missing.contains(path)) continue; // a file not found (Editor::MissingFiles)
        auto bytes = detail::ReadFile(path);
        if (!bytes) {
            failed(path, Base::Describe(bytes.error()));
            continue;
        }
        auto font = Text::FontData::FromBytes(std::move(bytes).value());
        if (!font) {
            failed(path, "not a font: " + Base::Describe(font.error()));
            continue;
        }
        if (auto added = text.AddFont(path, *font); !added) failed(path, "not a font: " + Base::Describe(added.error()));
    }
    const auto substitute = [&]() -> std::string {
        if (!preview.substitute) {
            auto handle = requests.Add<Image::ImageData>(kSubstituteKey, SubstitutePicture());
            if (!handle) return {};
            preview.substitute = std::move(handle).value();
        }
        return preview.substitute->Id().Text();
    };
    for (UiCanvas& canvas : copy.canvases) {
        ForEachImage(canvas.children, [&](UiElement& element) {
            // A picture read from a value source is an asset id of the game's, which names no file here. Without the
            // substitute it stays as written, and draws nothing.
            if (element.textureSource) {
                if (std::string id = substitute(); !id.empty()) {
                    element.textureSource.reset();
                    element.textureAsset = std::move(id);
                }
                return;
            }
            const std::string path = element.textureAsset;
            const auto drawn = [&]() -> std::optional<std::string> {
                if (editor.Broken().ReasonOf(PathField::OfTexture(canvas.id, element.id)) != nullptr) return std::nullopt;
                if (const auto known = preview.images.find(path); known != preview.images.end()) {
                    return known->second.Id().Text();
                }
                if (const auto known = preview.failed.find(path); known != preview.failed.end()) {
                    preview.problems.push_back(path + ": " + known->second);
                    return std::nullopt;
                }
                if (missing.contains(path)) return std::nullopt;
                Picture added = AddPicture(path, requests);
                if (!added.handle) {
                    failed(path, std::move(added.why));
                    return std::nullopt;
                }
                std::string id = added.handle->Id().Text();
                preview.images.emplace(path, std::move(*added.handle));
                return id;
            }();
            if (drawn) {
                element.textureAsset = *drawn;
            } else if (std::string id = substitute(); !id.empty()) {
                element.textureAsset = std::move(id);
            }
        });
    }
    preview.document = std::make_shared<const UiDocument>(std::move(copy));
}

// The copy shown with one element's rect changed (a rect alone changed since the copy was built: RectChange).
void PatchPreviewRect(PreviewEntities& preview, const RectChange& change) {
    UiDocument copy = *preview.document;
    if (UiCanvas* canvas = detail::FindCanvas(copy, change.canvas)) {
        if (UiElement* element = detail::FindElement(canvas->children, change.element)) element->rect = change.rect;
    }
    preview.document = std::make_shared<const UiDocument>(std::move(copy));
}

// The preview camera on a render target the size of the canvas panel (made anew when it changes: RenderTargets has no
// resize), and the root showing the copy of the document (built again when the Editor's revision or the files found
// change), its bindings at their preview values (and as the preview's actions set them in interactive mode).
K::SystemResult PlacePreview(
    K::ResMut<EditorState> state, K::ResMut<R::RenderTargets> targets, K::Res<WorldAsset::AssetRequests> requests,
    K::ResMut<Ui::UiText> text, K::MessageReader<Ui::UiAction> actions,
    K::Spawn<K::Bundle<C::Camera, C::Camera2d, C::CameraTarget, C::Projection, C::ComputedCamera, C::CameraView,
                       T::Transform, T::GlobalTransform, R::ClearColorConfig>>
        spawnCamera,
    K::Spawn<K::Bundle<Ui::UiRoot, Ui::UiBindings>> spawnRoot,
    K::Query<K::Write<C::CameraTarget>> cameras, K::Query<K::Write<Ui::UiRoot>, K::Write<Ui::UiBindings>> roots) {
    EditorState& s = state.Get();
    PreviewEntities& preview = *s.preview;
    if (!s.view) return {};
    const Math::Vec2i size = s.view->size;
    if (!preview.target || preview.targetSize != size) {
        if (preview.target) targets.Get().Release(*preview.target);
        preview.target = targets.Get().Create(
            R::SourceTargetDesc{R::TargetSize{static_cast<std::uint32_t>(size.x), static_cast<std::uint32_t>(size.y)}});
        preview.targetSize = size;
    }
    if (!preview.camera) {
        const T::Transform at{};
        auto id = spawnCamera.New(C::Camera{}, C::Camera2d{}, *preview.target,
                                  C::Projection{C::OrthographicProjection::Default2d()}, C::ComputedCamera{},
                                  C::CameraView{}, at, T::GlobalTransform{T::ToMatrix(at)},
                                  R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kBackground});
        if (!id) return Base::Err(std::move(id).error());
        preview.camera = *id;
        return {};
    }
    if (!cameras.Contains(*preview.camera)) return {}; // spawned this frame, there after the sync point
    if (cameras.Get<C::CameraTarget>(*preview.camera)->id != preview.target->id) {
        *cameras.GetMut<C::CameraTarget>(*preview.camera) = *preview.target;
    }

    const std::uint64_t revision = s.editor->Revision();
    const bool rebuilt = preview.revision != revision || preview.filesGeneration != s.files.generation;
    if (rebuilt) {
        const bool rectAlone = preview.document && preview.filesGeneration == s.files.generation && s.rectChange &&
                               preview.revision == s.rectChange->before && revision == s.rectChange->after;
        if (rectAlone) {
            PatchPreviewRect(preview, *s.rectChange);
        } else {
            BuildPreview(s, preview, *requests, text.Get());
        }
        preview.revision = revision;
        preview.filesGeneration = s.files.generation;
    }
    const auto bindingsOf = [&] {
        Ui::UiBindings bindings;
        for (auto& [id, value] : Ui::PreviewBindings(*preview.document)) bindings.Set(id, std::move(value));
        return bindings;
    };
    if (!preview.root) {
        Ui::UiRoot root;
        root.document = preview.document;
        root.canvas = s.canvas;
        root.camera = *preview.camera;
        root.acceptsInput = s.view->acceptsInput;
        auto id = spawnRoot.New(std::move(root), bindingsOf());
        if (!id) return Base::Err(std::move(id).error());
        preview.root = *id;
        return {};
    }
    if (!roots.Contains(*preview.root)) return {};
    // Taken mutably only to change (a mutable access marks the component changed).
    const Ui::UiRoot& shown = *roots.Get<Ui::UiRoot>(*preview.root);
    if (rebuilt || shown.canvas != s.canvas || shown.acceptsInput != s.view->acceptsInput) {
        Ui::UiRoot& root = *roots.GetMut<Ui::UiRoot>(*preview.root);
        root.document = preview.document;
        root.canvas = s.canvas;
        root.acceptsInput = s.view->acceptsInput;
    }
    if (rebuilt) *roots.GetMut<Ui::UiBindings>(*preview.root) = bindingsOf();
    // The preview's actions: a slider's or a text field's value set into its binding, as a game would (master's
    // PreviewAdapter); each one noted.
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->root != *preview.root) continue;
        preview.actions.push_back(action->action + " from " + (action->element.empty() ? "the canvas" : action->element));
        if (preview.actions.size() > kActionsKept) preview.actions.erase(preview.actions.begin());
        const UiCanvas* canvas = detail::FindCanvas(*preview.document, s.canvas);
        const UiElement* element = canvas != nullptr ? detail::FindElement(canvas->children, action->element) : nullptr;
        if (element == nullptr || element->binding.empty()) continue;
        if (const auto* number = std::get_if<double>(&action->payload)) {
            roots.GetMut<Ui::UiBindings>(*preview.root)->Set(element->binding, *number);
        } else if (const auto* string = std::get_if<std::string>(&action->payload)) {
            roots.GetMut<Ui::UiBindings>(*preview.root)->Set(element->binding, *string);
        }
    }
    return {};
}

} // namespace

void AddPreview(K::Registrar& registrar, K::SystemOptions options) { registrar.AddSystem<&PlacePreview>(std::move(options)); }

} // namespace ui_editor::gui
