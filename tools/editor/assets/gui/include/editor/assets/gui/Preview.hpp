#pragma once

#include "editor/assets/Motion.hpp"
#include "editor/assets/Shown.hpp"
#include "editor/assets/gui/Pictures.hpp"
#include "editor/assets/gui/Stage.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/gui/EyeHand.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "audio_preview/PreviewPlayer.hpp"
#include "engine/audio/Clip.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// An asset as one sees or hears it, alone or beside what there would be in its place.
namespace editor::assets::gui {

// A model that a clip is played on.
struct Moved final {
    ShownModel model;
    std::vector<editor::gui::ImageRef> images; // as Subject's
    GYO::Engine::Model::AnimationClip clip;    // of its nodes
};

// One of the four, or why there is none.
struct Subject final {
    std::optional<ShownModel> model{};
    bool hasFront = false; // the model: which way that is, is shown
    std::vector<editor::gui::ImageRef> images{}; // of each material of the model; null: it has none, or it cannot be read
    editor::gui::ImageRef picture{};
    GYO::Engine::Audio::Clip sound{};
    std::shared_ptr<const GYO::Engine::Model::ModelData> clips{}; // and which of them
    std::uint32_t clip = 0;
    std::vector<Moved> moved{}; // all at once; none: its bones alone are seen
    std::string unread{};
};

// The World's, for the time of a frame.
struct Tools final {
    Stage& stage;
    Pictures& pictures;
    audio_preview::PreviewPlayer& preview;
};

class Preview final {
public:
    explicit Preview(std::optional<PlayerSize> player) : player_(player) {}

    // isSame: of the same asset as before, which one goes on looking at from where one is.
    void Show(Subject now, bool isSame = false);
    // What there would be instead; none: it is looked at alone.
    void Compare(std::optional<Subject> after);

    // Of a clip: how it is at that time of it.
    void MoveTo(double seconds) { seconds_ = seconds; }

    // In that much space from the cursor on.
    void Draw(const editor::gui::Speech& speech, Tools& tools, ImVec2 space);
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;
    [[nodiscard]] const Subject& Now() const noexcept { return sides_[0].subject; }

private:
    struct Side final {
        Subject subject;
        GYO::Engine::Math::Aabb bounds{}; // of what is seen as it is first
        std::vector<Pose> poses{};        // of each body, now
        editor::gui::EyeHand hand{};
        // Of the sound, as wide as it was drawn last.
        std::vector<WavePart> wave{};
        GYO::Engine::Audio::SoundHandle played{};
    };

    // What stands there, and how it moves.
    struct Body final {
        const ShownModel* model;
        const std::vector<editor::gui::ImageRef>* images;
        const GYO::Engine::Model::AnimationClip* clip;
    };
    enum class Bones : std::uint8_t { None = 1, Over, Alone };

    [[nodiscard]] static std::vector<Body> BodiesOf(const Subject& subject);
    [[nodiscard]] static bool Stands(const Subject& subject) { return subject.model || subject.clips; }
    [[nodiscard]] static Side SideOf(Subject subject);
    [[nodiscard]] bool HasPlayer() const { return player_ && showsPlayer_ && Now().model && !compares_; }
    // No model has it on: there is nothing else to see.
    [[nodiscard]] bool HasBonesAlone() const { return bones_ == Bones::Alone || (Now().clips && Now().moved.empty()); }
    [[nodiscard]] std::vector<Standing> OnStage() const;
    // Every body as it is at the time.
    void MoveBodies(Stage& stage);
    void DrawBones(const Side& side, const editor::gui::CameraPicture::Eye& eye, ImVec2 corner, float scale) const;
    void DrawModel(const editor::gui::Speech& speech, Side& side, editor::gui::CameraPicture& picture, ImVec2 size);
    void DrawMeasures(const editor::gui::Speech& speech, const Side& side, const editor::gui::CameraPicture::Eye& eye, ImVec2 corner, float scale) const;
    void DrawPicture(const Side& side, Tools& tools, ImVec2 size) const;
    void DrawSound(const editor::gui::Speech& speech, Side& side, Tools& tools, ImVec2 size);
    // What is chosen of how it is shown.
    void DrawChoices(const editor::gui::Speech& speech);

    std::optional<PlayerSize> player_;
    std::array<Side, 2> sides_; // what there is, and what there would be
    bool compares_ = false;
    bool isNew_ = true; // the stage has another
    bool stops_ = false; // what plays is looked at no more
    editor::gui::FlyView eye_{};
    bool looksAtAll_ = true;
    double seconds_ = 0;
    Bones bones_ = Bones::None;
    bool showsPlayer_ = true;
    bool showsLines_ = true;
    bool isWhole_ = true;     // a picture: or as large as it is
    std::size_t ground_ = 0;  // behind it
};

} // namespace editor::assets::gui
