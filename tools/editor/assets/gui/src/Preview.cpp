#include "editor/assets/gui/Preview.hpp"

#include "editor/assets/gui/Timeline.hpp"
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
constexpr float kArrow = 0.5F;     // metres, before the front of a model
constexpr float kArrowWide = 0.06F;
constexpr float kMostWave = 240;   // how high a sound is drawn
constexpr R::Color8 kPlayerColor{70, 105, 165, 255};
constexpr R::Color8 kHeadColor{225, 185, 155, 255};
constexpr R::Color8 kLineColor{255, 255, 255, 255};
constexpr R::Color8 kFrontColor{225, 120, 40, 255};
constexpr R::Color8 kMeasureColor{40, 52, 66, 255};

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

// Of the arrow that is before the front.
Math::Vec3 TipOf(const Math::Aabb& box) { return {(box.minimum.x + box.maximum.x) / 2, kLineWide, box.maximum.z + 0.2F + kArrow}; }

// None for one behind the eye.
std::optional<ImVec2> PixelOf(const Gui::CameraPicture::Eye& eye, const ImVec2 corner, const float scale, const Math::Vec3 point) {
    const auto camera = C::Compute(C::Camera{}, C::Projection{Gui::Projection()}, &eye.size);
    const auto pixel = C::WorldToViewport(camera, T::GlobalTransform{T::ToMatrix(eye.at)}, point);
    return pixel ? std::optional(ImVec2(corner.x + pixel->x / scale, corner.y + pixel->y / scale)) : std::nullopt;
}

} // namespace

std::vector<Preview::Body> Preview::BodiesOf(const Subject& subject) {
    std::vector<Body> bodies;
    if (subject.model) bodies.push_back({&*subject.model, &subject.images, nullptr});
    for (const Moved& one : subject.moved) bodies.push_back({&one.model, &one.images, &one.clip});
    return bodies;
}

Preview::Side Preview::SideOf(Subject subject) {
    Side side{.subject = std::move(subject)};
    if (side.subject.model) side.bounds = side.subject.model->bounds;
    if (!side.subject.clips) return side;
    const Model::ModelData& clips = *side.subject.clips;
    const auto first = [](const Model::ModelData& model, const Model::AnimationClip& clip) { return BoundsOf(model, PoseOf(model, &clip, 0, Model::Wrap::Clamp)); };
    if (side.subject.moved.empty()) side.bounds = first(clips, clips.clips[side.subject.clip]);
    bool isFirst = true;
    for (const Moved& one : side.subject.moved) {
        const Math::Aabb box = first(*one.model.model, one.clip);
        side.bounds = std::exchange(isFirst, false) ? box : Math::Merge(side.bounds, box);
    }
    return side;
}

void Preview::Show(Subject now, const bool isSame) {
    const auto before = Now().sound.View();
    const auto after = now.sound.View();
    // It goes on being heard.
    if (isSame && !compares_ && now.sound && before.channels == after.channels && std::ranges::equal(before.samples, after.samples)) return;
    sides_[0] = SideOf(std::move(now));
    sides_[1] = {};
    looksAtAll_ |= !isSame || compares_;
    compares_ = false;
    isNew_ = true;
    stops_ = true;
}

void Preview::Compare(std::optional<Subject> after) {
    looksAtAll_ |= compares_ != after.has_value(); // each has another room
    compares_ = after.has_value();
    sides_[1] = SideOf(after ? std::move(*after) : Subject{});
    isNew_ = true;
    stops_ = true;
}

std::vector<Standing> Preview::OnStage() const {
    std::vector<Standing> all;
    if (!Stands(Now())) return all;
    for (std::size_t which = 0; which < (compares_ ? 2U : 1U) && !HasBonesAlone(); ++which) {
        std::size_t pose = 0;
        for (const Body& body : BodiesOf(sides_[which].subject)) {
            const Model::ModelData& model = *body.model->model;
            for (std::uint32_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
                const std::uint32_t material = model.meshes[mesh].material;
                Standing one{.model = body.model->model, .mesh = mesh, .isLit = true, .isBefore = which == 0, .isAfter = which == 1};
                if (body.clip != nullptr) one.pose = pose;
                if (material < body.images->size()) one.image = (*body.images)[material];
                one.color = ColorOf(model, material, one.image != nullptr);
                all.push_back(std::move(one));
            }
            ++pose;
        }
    }
    const Math::Aabb& box = sides_[0].bounds;
    if (showsLines_) {
        for (int line = -kLines; line <= kLines; ++line) {
            const auto at = static_cast<float>(line);
            all.push_back(Block({at, 0, 0}, {kLineWide, kLineWide, 2 * kLines}, kLineColor));
            all.push_back(Block({0, 0, at}, {2 * kLines, kLineWide, kLineWide}, kLineColor));
        }
    }
    if (Now().hasFront) {
        // On the ground, to +Z.
        const Math::Vec3 tip = TipOf(box);
        all.push_back(Block(tip - Math::Vec3{0, 0, kArrow / 2}, {kArrowWide, kLineWide, kArrow}, kFrontColor));
        for (const float side : {-1.0F, 1.0F}) {
            constexpr float kHalf = kArrow / 5;
            Standing barb = Block(tip + Math::Vec3{side, 0, -1} * (kHalf * std::numbers::sqrt2_v<float> / 2), {kArrowWide, kLineWide, 2 * kHalf}, kFrontColor);
            barb.at.rotation = Math::MakeQuaternionFromAxisAngle({0, 1, 0}, -side * std::numbers::pi_v<float> / 4);
            all.push_back(std::move(barb));
        }
    }
    if (compares_ || !Now().model) return all;
    if (HasPlayer()) {
        const auto height = static_cast<float>(player_->height);
        const auto wide = static_cast<float>(player_->radius) * 2;
        const float head = height / 7;
        const Math::Vec3 foot = BesideOf(box, *player_);
        all.push_back(Block(foot + Math::Vec3{0, (height - head) / 2, 0}, {wide, height - head, wide / 2}, kPlayerColor));
        all.push_back(Block(foot + Math::Vec3{0, height - head / 2, 0}, {head, head, head}, kHeadColor));
    }
    const float high = box.maximum.y - box.minimum.y;
    all.push_back(Block({box.minimum.x - 0.15F, box.minimum.y + high / 2, 0}, {kLineWide, high, kLineWide}, kMeasureColor));
    return all;
}

void Preview::MoveBodies(Stage& stage) {
    Side& side = sides_[0];
    side.poses.clear();
    for (const Body& body : BodiesOf(side.subject)) side.poses.push_back(PoseOf(*body.model->model, body.clip, seconds_, Model::Wrap::Clamp));
    if (side.poses.empty() && side.subject.clips) {
        const Model::ModelData& clips = *side.subject.clips;
        side.poses.push_back(PoseOf(clips, &clips.clips[side.subject.clip], seconds_, Model::Wrap::Clamp));
    }
    stage.Move(side.poses);
}

// ---- the window

void Preview::Draw(const Gui::Speech& speech, Tools& tools, const ImVec2 space) {
    MoveBodies(tools.stage);
    if (std::exchange(isNew_, false)) tools.stage.Show(OnStage());
    if (std::exchange(stops_, false)) tools.preview.Stop(Time::Now());
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const std::size_t count = compares_ ? 2 : 1;
    const bool isSound = static_cast<bool>(Now().sound);
    // A sound is as wide as there is room for: the two are one under the other.
    const ImVec2 size = !compares_ ? space
                        : isSound  ? ImVec2(space.x, (space.y - kBetween) / 2)
                                   : ImVec2((space.x - kBetween) / 2, space.y);
    if (looksAtAll_ && Stands(Now()) && size.x > 0 && size.y > 0) {
        looksAtAll_ = false;
        Math::Aabb box = sides_[0].bounds;
        if (HasPlayer()) { // both are seen
            box.maximum.x = BesideOf(box, *player_).x + static_cast<float>(player_->radius);
            box.minimum.y = std::min(box.minimum.y, 0.0F);
            box.maximum.y = std::max(box.maximum.y, static_cast<float>(player_->height));
        }
        if (Now().hasFront) box.maximum.z = TipOf(box).z;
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
        } else if (Stands(side.subject)) {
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
        return Gui::ChoiceButton(text + "###" + word, isOn, color::kOrange);
    };
    if (Stands(Now())) {
        const bool hasBones = Now().clips || Now().model->bones > 0;
        if (hasBones && (Now().model || !Now().moved.empty())) {
            for (const auto& [bones, word] : {std::pair{Bones::None, "asset.model_alone"}, std::pair{Bones::Over, "asset.bones_over"}, std::pair{Bones::Alone, "asset.bones_alone"}}) {
                if (!toggle(word, bones_ == bones, bones == Bones::None)) continue;
                bones_ = bones;
                isNew_ = true;
            }
        }
        if (Now().model && player_ && toggle("asset.player", showsPlayer_, !hasBones)) {
            showsPlayer_ = !showsPlayer_;
            isNew_ = true;
            looksAtAll_ = true;
        }
        if (toggle("asset.lines", showsLines_, !hasBones && !player_)) {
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
    const Math::Vec3 middle = MiddleOf(side.bounds);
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
    if (compares_) return;
    if (bones_ != Bones::None || HasBonesAlone()) DrawBones(side, *picture.eye, corner, scale);
    if (side.subject.model) DrawMeasures(speech, side, *picture.eye, corner, scale);
}

void Preview::DrawBones(const Side& side, const Gui::CameraPicture::Eye& eye, const ImVec2 corner, const float scale) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const auto draw = [&](const Model::ModelData& model, const Pose& pose, const auto& isBone) {
        const auto pixelOf = [&](const std::uint32_t node) { return PixelOf(eye, corner, scale, Math::TransformPoint(pose[node], {})); };
        for (std::uint32_t node = 0; node < model.nodes.size(); ++node) {
            const std::uint32_t parent = model.nodes[node].parent;
            const auto to = isBone(node) ? pixelOf(node) : std::nullopt;
            if (!to) continue;
            const auto from = parent != Model::kNoParent && isBone(parent) ? pixelOf(parent) : std::nullopt;
            if (from) list.AddLine(*from, *to, color::kBlue, 2);
            list.AddCircleFilled(*to, 2.5F, color::kChosen);
        }
    };
    const std::vector<Body> bodies = BodiesOf(side.subject);
    if (bodies.empty()) return draw(*side.subject.clips, side.poses.front(), [](std::uint32_t) { return true; });
    for (std::size_t at = 0; at < bodies.size(); ++at) {
        const Model::ModelData& model = *bodies[at].model->model;
        std::vector<bool> isBone(model.nodes.size());
        for (const Model::Skin& skin : model.skins) {
            for (const std::uint32_t joint : skin.joints) isBone[joint] = true;
        }
        draw(model, side.poses[at], [&](const std::uint32_t node) { return isBone[node]; });
    }
}

void Preview::DrawMeasures(const Gui::Speech& speech, const Side& side, const Gui::CameraPicture::Eye& eye, const ImVec2 corner, const float scale) const {
    const ImVec2 end{corner.x + static_cast<float>(eye.size.physicalSize.x) / scale, corner.y + static_cast<float>(eye.size.physicalSize.y) / scale};
    const auto plate = [&](const Math::Vec3 point, const std::string& text, const ImU32 back) {
        const auto pixel = PixelOf(eye, corner, scale, point);
        if (pixel && pixel->x >= corner.x && pixel->y >= corner.y && pixel->x <= end.x && pixel->y <= end.y) Gui::Plate(*pixel, text).Draw(back);
    };
    const Math::Aabb& box = side.bounds;
    plate({box.minimum.x - 0.15F, (box.minimum.y + box.maximum.y) / 2, 0}, Gui::Metres(box.maximum.y - box.minimum.y), color::kLabel);
    if (side.subject.hasFront) plate(TipOf(box), speech("asset.front"), color::kOrange);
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
    const auto seconds = [](const std::uint32_t frame) { return SecondsText(static_cast<double>(frame) / Audio::kSampleRate); };
    ImGui::TextUnformatted(speech("asset.of_seconds", {{"now", seconds(at)}, {"all", seconds(frames)}}).c_str());
}

std::vector<Gui::Hint> Preview::Hints(const Gui::Speech& speech) const {
    std::vector<Gui::Hint> hints;
    const auto add = [&](const char* key, const char* does) { hints.push_back({speech(key), speech(does)}); };
    if (Stands(Now())) {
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
