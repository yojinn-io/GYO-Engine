#pragma once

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
#include <optional>
#include <string>
#include <vector>

// An asset as one sees or hears it, alone or beside what there would be in its place.
namespace editor::assets::gui {

// One of the three, or why there is none.
struct Subject final {
    std::optional<ShownModel> model{};
    std::vector<editor::gui::ImageRef> images{}; // of each material of the model; null: it has none, or it cannot be read
    editor::gui::ImageRef picture{};
    GYO::Engine::Audio::Clip sound{};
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
    // As all of it is seen.
    void LookAtAll() noexcept { looksAtAll_ = true; }

    // In the space there is.
    void Draw(const editor::gui::Speech& speech, Tools& tools);
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;
    [[nodiscard]] const Subject& Now() const noexcept { return sides_[0].subject; }

private:
    struct Side final {
        Subject subject;
        editor::gui::EyeHand hand{};
        // Of the sound, as wide as it was drawn last.
        std::vector<WavePart> wave{};
        GYO::Engine::Audio::SoundHandle played{};
    };

    [[nodiscard]] std::vector<Standing> OnStage() const;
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
    bool showsPlayer_ = true;
    bool showsLines_ = true;
    bool isWhole_ = true;     // a picture: or as large as it is
    std::size_t ground_ = 0;  // behind it
};

} // namespace editor::assets::gui
