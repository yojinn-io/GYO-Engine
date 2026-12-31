#include "editor/assets/gui/Preview.hpp"

#include "editor/foundation/gui/Icons.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "plugins/imgui/ImguiFrame.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <utility>

namespace editor::assets::gui {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace C = GYO::Engine::Camera;
namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Time = GYO::Engine::Time;
namespace color = editor::gui::color;

constexpr float kMargin = 14;
constexpr float kBetween = 3;      // the two sides
constexpr int kLines = 5;          // of a metre, each way
constexpr float kLineWide = 0.01F;
constexpr float kNearest = 0.3F;   // metres from the middle of a model
constexpr float kFarthest = 60;
constexpr float kSquare = 16;      // of the ground behind a picture
constexpr float kMostWave = 240;   // how high a sound is drawn
constexpr R::Color8 kPlayerColor{70, 105, 165, 255};
constexpr R::Color8 kHeadColor{225, 185, 155, 255};
constexpr R::Color8 kLineColor{255, 255, 255, 255};
constexpr R::Color8 kMeasureColor{40, 52, 66, 255};
constexpr R::Color8 kFrontColor{255, 138, 31, 255};

Standing Block(const Math::Vec3 center, const Math::Vec3 size, const R::Color8 rgba) {
    Standing block{.model = Gui::CubeModel(), .image = Gui::Shades(), .color = rgba};
    block.at.translation = center;
    block.at.scale = size;
    return block;
}

// As the game has it: a picture is not tinted.
R::Color8 ColorOf(const Model::ModelData& model, const std::uint32_t material, const bool hasPicture) {
    if (hasPicture || material >= model.materials.size()) return {255, 255, 255, 255};
    const auto byte = [](const float linear) { return static_cast<std::uint8_t>(std::lround(std::clamp(Math::EncodeSrgb(linear), 0.0F, 1.0F) * 255)); };
    const auto& base = model.materials[material].baseColor;
    return {byte(base[0]), byte(base[1]), byte(base[2]), 255};
}

Math::Vec3 MiddleOf(const Math::Aabb& box) { return (box.minimum + box.maximum) * 0.5F; }

// How far it reaches to the side a player stands at.
Math::Vec3 BesideOf(const Math::Aabb& box, const PlayerSize& player) {
    return {box.maximum.x + 0.4F + static_cast<float>(player.radius), 0, 0};
}

std::string Seconds(const double seconds) {
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), "%.2f", seconds);
    return text.data();
}

} // namespace

void Preview::Show(Subject now, const bool isSame) {
    sides_[0] = {.subject = std::move(now)};
    sides_[1] = {};
    looksAtAll_ |= !isSame || compares_;
    compares_ = false;
    isNew_ = true;
    stops_ = true;
}

void Preview::Compare(std::optional<Subject> after) {
    looksAtAll_ |= compares_ != after.has_value(); // each has another room
    compares_ = after.has_value();
    sides_[1] = {.subject = after ? std::move(*after) : Subject{}};
    isNew_ = true;
    stops_ = true;
}

std::vector<Standing> Preview::OnStage() const {
    std::vector<Standing> all;
    if (!Now().model) return all;
    for (std::size_t which = 0; which < (compares_ ? 2U : 1U); ++which) {
        const Subject& subject = sides_[which].subject;
        if (!subject.model) continue;
        const Model::ModelData& model = *subject.model->model;
        for (std::uint32_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
            const std::uint32_t material = model.meshes[mesh].material;
            Standing one{.model = subject.model->model, .mesh = mesh, .isLit = true, .isBefore = which == 0, .isAfter = which == 1};
            if (material < subject.images.size()) one.image = subject.images[material];
            one.color = ColorOf(model, material, one.image != nullptr);
            all.push_back(std::move(one));
        }
    }
    const Math::Aabb& box = Now().model->bounds;
    if (showsLines_) {
        for (int line = -kLines; line <= kLines; ++line) {
            const auto at = static_cast<float>(line);
            all.push_back(Block({at, 0, 0}, {kLineWide, kLineWide, 2 * kLines}, kLineColor));
            all.push_back(Block({0, 0, at}, {2 * kLines, kLineWide, kLineWide}, kLineColor));
        }
    }
    if (compares_) return all;
    if (showsPlayer_ && player_) {
        const auto height = static_cast<float>(player_->height);
        const auto wide = static_cast<float>(player_->radius) * 2;
        const float head = height / 7;
        const Math::Vec3 foot = BesideOf(box, *player_);
        all.push_back(Block(foot + Math::Vec3{0, (height - head) / 2, 0}, {wide, height - head, wide / 2}, kPlayerColor));
        all.push_back(Block(foot + Math::Vec3{0, height - head / 2, 0}, {head, head, head}, kHeadColor));
    }
    const float high = box.maximum.y - box.minimum.y;
    all.push_back(Block({box.minimum.x - 0.15F, box.minimum.y + high / 2, 0}, {kLineWide, high, kLineWide}, kMeasureColor));
    Standing front{.model = Gui::ArrowModel(), .image = Gui::Shades(), .color = kFrontColor};
    front.at.translation = {0, 0.02F, box.maximum.z + 0.1F};
    front.at.scale = {0.5F, 0.5F, 0.5F};
    all.push_back(std::move(front));
    return all;
}

// ---- the window

void Preview::Draw(const Gui::Speech& speech, Tools& tools, const ImVec2 space) {
    if (std::exchange(isNew_, false)) tools.stage.Show(OnStage());
    if (std::exchange(stops_, false)) tools.preview.Stop(Time::Now());
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const std::size_t count = compares_ ? 2 : 1;
    const bool isSound = static_cast<bool>(Now().sound);
    // A sound is as wide as there is room for: the two are one under the other.
    const ImVec2 size = !compares_ ? space
                        : isSound  ? ImVec2(space.x, (space.y - kBetween) / 2)
                                   : ImVec2((space.x - kBetween) / 2, space.y);
    if (looksAtAll_ && Now().model && size.x > 0 && size.y > 0) {
        looksAtAll_ = false;
        Math::Aabb box = Now().model->bounds;
        if (showsPlayer_ && player_ && !compares_) { // both are seen
            box.maximum.x = BesideOf(box, *player_).x + static_cast<float>(player_->radius);
            box.minimum.y = std::min(box.minimum.y, 0.0F);
            box.maximum.y = std::max(box.maximum.y, static_cast<float>(player_->height));
        }
        eye_ = {};
        // From the front, a little to the side and from above.
        Gui::Turn(eye_, std::numbers::pi_v<float> - 0.4F, 0.15F);
        Gui::Aim(eye_, MiddleOf(box), Math::Length(box.maximum - box.minimum) / 2 * 1.25F, size.x / size.y);
    }
    for (std::size_t which = 0; which < count; ++which) {
        Side& side = sides_[which];
        ImGui::PushID(which == 0 ? "now" : "then");
        const auto at = static_cast<float>(which);
        const ImVec2 low = isSound ? ImVec2(corner.x, corner.y + at * (size.y + kBetween)) : ImVec2(corner.x + at * (size.x + kBetween), corner.y);
        ImGui::SetCursorScreenPos(low);
        if (!side.subject.unread.empty()) {
            ImGui::SetCursorScreenPos({low.x + kMargin, low.y + kMargin + ImGui::GetFrameHeight()});
            Gui::ColoredWrapped(color::kError, speech("asset.unread"));
            ImGui::SetCursorScreenPos({low.x + kMargin, ImGui::GetCursorScreenPos().y});
            Gui::ColoredWrapped(color::kMuted, side.subject.unread);
        } else if (side.subject.model) {
            DrawModel(speech, side, which == 0 ? tools.stage.before : tools.stage.after, size);
        } else if (side.subject.picture) {
            DrawPicture(side, tools, size);
        } else if (side.subject.sound) {
            DrawSound(speech, side, tools, size);
        }
        if (compares_) {
            const std::string name = speech(which == 0 ? "asset.now" : "asset.then");
            Gui::Plate({low.x + kMargin + ImGui::CalcTextSize(name.c_str()).x / 2, low.y + kMargin + ImGui::GetFrameHeight()}, name).Draw(which == 0 ? color::kLabel : color::kChosen);
        }
        ImGui::PopID();
    }
    if (compares_) return;
    ImGui::SetCursorScreenPos({corner.x + kMargin, corner.y + kMargin});
    DrawChoices(speech);
}

void Preview::DrawChoices(const Gui::Speech& speech) {
    // Beside the last, or under it.
    const auto toggle = [&](const char* word, const bool isOn, const bool isFirst) {
        const std::string text = speech(word);
        if (!isFirst) Gui::BesideIfRoom(text);
        ImGui::PushStyleColor(ImGuiCol_Text, isOn ? color::kOrange : color::kMuted);
        const bool pressed = ImGui::Button((text + "###" + word).c_str());
        ImGui::PopStyleColor();
        return pressed;
    };
    if (Now().model) {
        if (player_ && toggle("asset.player", showsPlayer_, true)) {
            showsPlayer_ = !showsPlayer_;
            isNew_ = true;
            looksAtAll_ = true;
        }
        if (toggle("asset.lines", showsLines_, !player_)) {
            showsLines_ = !showsLines_;
            isNew_ = true;
        }
    } else if (Now().picture) {
        if (toggle("asset.whole", isWhole_, true)) isWhole_ = true;
        if (toggle("asset.as_large", !isWhole_, false)) isWhole_ = false;
        std::size_t which = 0;
        for (const char* const word : {"asset.ground_squares", "asset.ground_white", "asset.ground_black"}) {
            if (toggle(word, ground_ == which, false)) ground_ = which;
            ++which;
        }
    }
}

void Preview::DrawModel(const Gui::Speech& speech, Side& side, Gui::CameraPicture& picture, const ImVec2 size) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    if (size.x < 1 || size.y < 1) return;
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("view", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const Math::Vec3 middle = MiddleOf(side.subject.model->bounds);
    static_cast<void>(side.hand.Move(eye_, size.y, [&] { return middle; }));
    if (const float wheel = ImGui::GetIO().MouseWheel; ImGui::IsItemHovered() && wheel != 0) {
        const float away = std::max(Math::Length(eye_.eye - middle), 1e-3F);
        const float next = std::clamp(away * std::pow(Gui::kZoomPerNotch, wheel), std::min(away, kNearest), std::max(away, kFarthest));
        Gui::Zoom(eye_, middle, next / away);
    }
    if (ImGui::IsItemHovered() && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false)) looksAtAll_ = true;
    const float scale = std::max(ImGui::GetIO().DisplayFramebufferScale.x, 1e-3F);
    const C::TargetSize pixels{{std::max(static_cast<std::int32_t>(size.x * scale), 1), std::max(static_cast<std::int32_t>(size.y * scale), 1)}, 1.0F};
    picture.eye = Gui::CameraPicture::Eye{pixels, Gui::TransformOf(eye_)};
    if (!picture.Target()) return;
    ImGui::GetWindowDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(GYO::Plugins::Imgui::ImguiTargetTexture(*picture.Target()))), corner,
                                         {corner.x + size.x, corner.y + size.y});
    if (!compares_) DrawMeasures(speech, side, *picture.eye, corner, scale);
}

void Preview::DrawMeasures(const Gui::Speech& speech, const Side& side, const Gui::CameraPicture::Eye& eye, const ImVec2 corner, const float scale) const {
    const auto camera = C::Compute(C::Camera{}, C::Projection{Gui::Projection()}, &eye.size);
    const T::GlobalTransform from{T::ToMatrix(eye.at)};
    const auto plate = [&](const Math::Vec3 point, const std::string& text, const ImU32 back) {
        const auto pixel = C::WorldToViewport(camera, from, point);
        if (!pixel || pixel->x < 0 || pixel->y < 0 || pixel->x > static_cast<float>(eye.size.physicalSize.x) || pixel->y > static_cast<float>(eye.size.physicalSize.y)) return;
        Gui::Plate({corner.x + pixel->x / scale, corner.y + pixel->y / scale}, text).Draw(back);
    };
    const Math::Aabb& box = side.subject.model->bounds;
    plate({box.minimum.x - 0.15F, (box.minimum.y + box.maximum.y) / 2, 0}, Gui::Metres(box.maximum.y - box.minimum.y), color::kLabel);
    plate({0, 0, box.maximum.z + 0.7F}, speech("asset.front"), color::kChosen);
    if (!showsPlayer_ || !player_) return;
    const Math::Vec3 foot = BesideOf(box, *player_);
    plate({foot.x, static_cast<float>(player_->height) + 0.05F, 0}, speech("asset.player_is", {{"height", Gui::Metres(player_->height)}}), color::kLabel);
}

void Preview::DrawPicture(const Side& side, Tools& tools, ImVec2 size) const {
    // Under what is said and chosen above it, which it would cover.
    const float above = ImGui::GetFrameHeight() + 2 * kMargin;
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + above);
    size.y -= above;
    if (size.x < 1 || size.y < 1) return;
    const auto& image = side.subject.picture;
    const ImVec2 whole(static_cast<float>(image->Width()), static_cast<float>(image->Height()));
    // Not a picture larger than it is, unless it is a few pixels: those are told apart then.
    const float fits = std::max(std::min((size.x - 2 * kMargin) / whole.x, (size.y - kMargin) / whole.y), 0.01F);
    const float scale = isWhole_ || compares_ ? (fits > 8 ? 8 : fits > 1 ? 1 : fits) : 1;
    const ImVec2 shown(whole.x * scale, whole.y * scale);
    ImGui::BeginChild("picture", size, ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::SetCursorPos({std::max((size.x - shown.x) / 2, kMargin), std::max((size.y - shown.y) / 2, 0.0F)});
    const ImVec2 low = ImGui::GetCursorScreenPos();
    const ImVec2 high(low.x + shown.x, low.y + shown.y);
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.AddRectFilled(low, high, ground_ == 2 ? IM_COL32_BLACK : IM_COL32_WHITE);
    if (ground_ == 0) {
        const ImVec2 from = list.GetClipRectMin();
        const ImVec2 to = list.GetClipRectMax();
        for (int row = std::max(static_cast<int>((from.y - low.y) / kSquare), 0); low.y + static_cast<float>(row) * kSquare < std::min(high.y, to.y); ++row) {
            for (int column = std::max(static_cast<int>((from.x - low.x) / kSquare), 0); low.x + static_cast<float>(column) * kSquare < std::min(high.x, to.x); ++column) {
                if ((row + column) % 2 == 0) continue;
                const ImVec2 at(low.x + static_cast<float>(column) * kSquare, low.y + static_cast<float>(row) * kSquare);
                list.AddRectFilled(at, {std::min(at.x + kSquare, high.x), std::min(at.y + kSquare, high.y)}, color::kLine);
            }
        }
    }
    ImGui::Image(tools.pictures.Of(image), shown);
    ImGui::EndChild();
}

void Preview::DrawSound(const Gui::Speech& speech, Side& side, Tools& tools, const ImVec2 size) {
    const Audio::Clip& clip = side.subject.sound;
    const float width = size.x - 2 * kMargin;
    const float height = std::min(size.y - 3 * kMargin - 2 * ImGui::GetFrameHeight(), kMostWave);
    if (width < 1 || height < 1) return;
    const auto parts = static_cast<std::size_t>(width);
    if (side.wave.size() != parts) side.wave = WaveOf(clip, parts);
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 low(corner.x + kMargin, corner.y + (size.y - height) / 2);
    const ImVec2 high(low.x + width, low.y + height);
    ImGui::SetCursorScreenPos(low);
    ImGui::InvisibleButton("wave", {width, height});
    const std::uint32_t frames = clip.View().frames;
    const auto play = [&](const std::uint32_t from) {
        tools.preview.Play(clip, 1, Time::Now(), from);
        side.played = tools.preview.Current();
    };
    if (ImGui::IsItemActivated()) play(static_cast<std::uint32_t>(std::clamp((ImGui::GetMousePos().x - low.x) / width, 0.0F, 0.999F) * static_cast<float>(frames)));
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.AddRectFilled(low, high, color::kSoft, 6);
    const float middle = (low.y + high.y) / 2;
    for (std::size_t at = 0; at < side.wave.size(); ++at) {
        const float x = low.x + static_cast<float>(at);
        const auto& [least, most] = side.wave[at];
        list.AddRectFilled({x, middle - most * height / 2}, {x + 1, std::max(middle - least * height / 2, middle - most * height / 2 + 1)}, color::kOrange);
    }
    const Audio::Playhead playhead = tools.preview.Position();
    const bool plays = side.played.Valid() && tools.preview.Current() == side.played && playhead.status != Audio::Playhead::Status::NotPlaying;
    const std::uint32_t at = plays ? playhead.clipFrame : 0;
    if (plays) {
        const float x = low.x + width * static_cast<float>(at) / static_cast<float>(frames);
        list.AddRectFilled({x - 1, low.y}, {x + 1, high.y}, color::kChosen);
    }
    ImGui::SetCursorScreenPos({low.x, high.y + kMargin / 2});
    ImGui::BeginDisabled(!tools.preview.CanPlay());
    if (Gui::IconTextButton(plays ? "stop" : "play", speech(plays ? "asset.stop" : "asset.play") + "###play")) {
        if (plays) tools.preview.Stop(Time::Now());
        else play(0);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (!tools.preview.CanPlay()) return Gui::Colored(color::kMuted, speech("asset.no_device"));
    const auto seconds = [](const std::uint32_t frame) { return Seconds(static_cast<double>(frame) / Audio::kSampleRate); };
    ImGui::TextUnformatted(speech("asset.of_seconds", {{"now", seconds(at)}, {"all", seconds(frames)}}).c_str());
}

std::vector<Gui::Hint> Preview::Hints(const Gui::Speech& speech) const {
    std::vector<Gui::Hint> hints;
    const auto add = [&](const char* key, const char* does) { hints.push_back({speech(key), speech(does)}); };
    if (Now().model) {
        add("hint.asset_right", "hint.asset_look");
        add("hint.asset_middle", "hint.asset_around");
        add("hint.asset_wheel", "hint.asset_nearer");
        hints.push_back({"F", speech("hint.asset_whole")});
    } else if (Now().sound) {
        add("hint.asset_wave", "hint.asset_from_there");
    }
    return hints;
}

} // namespace editor::assets::gui
