#include "client/SettingsPage.hpp"

#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "object_fps_pvp/client/NamedKey.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/base/Log.hpp"
#include "engine/input/Input.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <span>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
namespace WA = GYO::Engine::WorldAsset;

using present::Tell;
using present::UiLine;

namespace {

struct CloseUnshownSettingsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CloseUnshownSettings";
};

// ---- The table of the settings: each tab's rows, from the top.

// A number on a slider: what the page offers. The setting itself may be past it (a file written by hand): it is kept
// until the player moves the slider.
struct Range final {
    double ClientSettings::*value = nullptr;
    double minimum = 0;
    double maximum = 1;
    double step = 1;
};

double OnStep(const Range& range, const double value) {
    const double steps = std::round((value - range.minimum) / range.step);
    return std::clamp(range.minimum + steps * range.step, range.minimum, range.maximum);
}

enum class RowKind : std::uint8_t {
    Choice,  // arrows on both sides: the value before and the next, round
    Switch,  // pressed only; its words say what a press does
    Slider,
};

struct SettingsRow final {
    UiLine name;
    RowKind kind;
    std::string (*words)(const present::UiLines&, const ClientSettings&);
    // The value before (-1) or the next (+1); a slider's are its range's steps.
    void (*turn)(ClientSettings&, int direction);
    void (*restore)(ClientSettings& to, const ClientSettings& defaults);
    Range range{};
};

template <auto Member>
void Flip(ClientSettings& settings, int) {
    settings.*Member = !(settings.*Member);
}
template <auto Member>
void Restore(ClientSettings& to, const ClientSettings& defaults) {
    to.*Member = defaults.*Member;
}
template <auto Member>
std::string OnOrOff(const present::UiLines& lines, const ClientSettings& settings) {
    return Tell(lines, settings.*Member ? UiLine::SettingsOn : UiLine::SettingsOff);
}

bool Borderless(const ClientSettings& settings) { return settings.window == W::WindowMode::BorderlessFullscreen; }

// By a size snprintf bounds: a file written by hand may have a number of any length.
std::string Printed(const char* const format, const double value) {
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), format, value);
    return std::string(text.data());
}
template <auto Member>
std::string Percent(const present::UiLines&, const ClientSettings& settings) {
    return Printed("%.0f%%", settings.*Member * 100.0);
}
template <auto Member>
std::string Hundredths(const present::UiLines&, const ClientSettings& settings) {
    return Printed("%.2f", settings.*Member);
}

// A row of a number, and one of a switch with the arrows: each of one setting.
template <auto Member>
constexpr SettingsRow SliderRow(const UiLine name, std::string (*const words)(const present::UiLines&, const ClientSettings&),
                                const double minimum, const double maximum, const double step) {
    return {name, RowKind::Slider, words, nullptr, &Restore<Member>, Range{Member, minimum, maximum, step}};
}
template <auto Member>
constexpr SettingsRow OnOffRow(const UiLine name) {
    return {name, RowKind::Choice, &OnOrOff<Member>, &Flip<Member>, &Restore<Member>};
}

constexpr std::array kDisplay{
    SettingsRow{UiLine::SettingsDisplayMode, RowKind::Choice,
                [](const present::UiLines& lines, const ClientSettings& s) {
                    return Tell(lines, Borderless(s) ? UiLine::SettingsDisplayModeBorderless : UiLine::SettingsDisplayModeWindowed);
                },
                [](ClientSettings& s, int) { s.window = Borderless(s) ? W::WindowMode::Windowed : W::WindowMode::BorderlessFullscreen; },
                &Restore<&ClientSettings::window>},
    // Fullscreen takes the screen's size: the size chosen is the window's when it is a window again.
    SettingsRow{UiLine::SettingsResolution, RowKind::Choice,
                [](const present::UiLines& lines, const ClientSettings& s) {
                    const std::string size = ResolutionText(s.resolution);
                    return Borderless(s) ? Tell(lines, UiLine::SettingsResolutionWindowed, {{"resolution", size}}) : size;
                },
                [](ClientSettings& s, const int direction) { s.resolution = NextResolution(s.resolution, direction); },
                &Restore<&ClientSettings::resolution>},
    SettingsRow{UiLine::SettingsAntiAliasing, RowKind::Choice,
                [](const present::UiLines& lines, const ClientSettings& s) {
                    if (s.antiAliasing == kAntiAliasingOff) return Tell(lines, UiLine::SettingsOff);
                    return Tell(lines, UiLine::SettingsAntiAliasingSamples, {{"samples", std::to_string(s.antiAliasing)}});
                },
                [](ClientSettings& s, const int direction) { s.antiAliasing = NextAntiAliasing(s.antiAliasing, direction); },
                &Restore<&ClientSettings::antiAliasing>},
    OnOffRow<&ClientSettings::vsync>(UiLine::SettingsVsync),
    SliderRow<&ClientSettings::brightness>(UiLine::SettingsBrightness, &Percent<&ClientSettings::brightness>, 0.5, 1.5, 0.05),
};

constexpr std::array kSound{
    SliderRow<&ClientSettings::masterVolume>(UiLine::SettingsVolume, &Percent<&ClientSettings::masterVolume>, 0.0, 1.0, 0.05),
};

constexpr std::array kControls{
    SliderRow<&ClientSettings::mouseSensitivity>(UiLine::SettingsMouse, &Hundredths<&ClientSettings::mouseSensitivity>, 0.1, 3.0, 0.05),
    SliderRow<&ClientSettings::mouseVerticalScale>(UiLine::SettingsMouseVertical, &Hundredths<&ClientSettings::mouseVerticalScale>, 0.5, 2.0, 0.05),
    OnOffRow<&ClientSettings::mouseInvertY>(UiLine::SettingsMouseInvert),
    SettingsRow{UiLine::SettingsDeveloper, RowKind::Switch,
                [](const present::UiLines& lines, const ClientSettings& s) {
                    return Tell(lines, s.developerMode ? UiLine::SettingsDeveloperIsOn : UiLine::SettingsDeveloperIsOff);
                },
                &Flip<&ClientSettings::developerMode>, &Restore<&ClientSettings::developerMode>},
};

// The rows the document has: a tab with fewer leaves the rest out.
constexpr std::size_t kRows = 5;
static_assert(kDisplay.size() <= kRows && kSound.size() <= kRows && kControls.size() <= kRows);
static_assert(kRows <= 10, "RowOf reads one digit");

struct TabEntry final {
    std::string_view word;    // the document's enum "tab"
    std::string_view action;  // its button's
    std::span<const SettingsRow> rows;
};
// By SettingsTab, in the order they stand in.
constexpr std::array<TabEntry, 3> kTabs{TabEntry{"display", "pvp.settings_display", kDisplay}, TabEntry{"sound", "pvp.settings_sound", kSound},
                                        TabEntry{"controls", "pvp.settings_controls", kControls}};
constexpr NamedKey kPreviousTabKey{I::KeyCode::Q, "Q"};
constexpr NamedKey kNextTabKey{I::KeyCode::E, "E"};

std::span<const SettingsRow> RowsOf(const SettingsTab tab) { return kTabs[static_cast<std::size_t>(tab)].rows; }

SettingsTab Beside(const SettingsTab tab, const int direction) {
    return static_cast<SettingsTab>((static_cast<std::size_t>(tab) + kTabs.size() + static_cast<std::size_t>(direction)) % kTabs.size());
}

// ---- The page on the document.

// The row of the tab an element is of: the document names a row's elements by its number at the end ("row_0", "next_0").
std::optional<std::size_t> RowOf(const SettingsTab tab, const std::string_view element) {
    if (element.size() < 2 || element[element.size() - 2] != '_') return std::nullopt;
    const char digit = element.back();
    if (digit < '0' || digit > '9') return std::nullopt;
    const auto at = static_cast<std::size_t>(digit - '0');
    return at < RowsOf(tab).size() ? std::optional(at) : std::nullopt;
}

// The row with the focus, whichever of its elements has it.
std::optional<std::size_t> FocusedRow(const SettingsTab tab, const Ui::UiRootState& state) {
    if (!state.focused) return std::nullopt;
    for (const auto& [id, node] : state.nodes) {
        if (node == *state.focused) return RowOf(tab, id);
    }
    return std::nullopt;
}

Ui::UiBindings Shown(const present::UiLines& lines, const SettingsPage& page, const std::optional<std::size_t> focused) {
    Ui::UiBindings bindings;
    bindings.Set("over_game", page.overGame);
    bindings.Set("tab", std::string(kTabs[static_cast<std::size_t>(page.tab)].word));
    bindings.Set("tab_keys", Tell(lines, UiLine::SettingsTabKeys, {{"previous", std::string(kPreviousTabKey.name)}, {"next", std::string(kNextTabKey.name)}}));
    bindings.Set("settings_status", page.status);
    for (std::size_t at = 0; at < kRows; ++at) {
        const std::string number = "_" + std::to_string(at);
        const bool there = at < RowsOf(page.tab).size();
        // A row left out is not laid out, so what it would say does not matter; its bindings must be there all the same.
        const SettingsRow& row = RowsOf(page.tab)[there ? at : 0];
        const bool slider = row.kind == RowKind::Slider;
        bindings.Set("on" + number, focused == at);
        bindings.Set("name" + number, Tell(lines, row.name));
        bindings.Set("value" + number, row.words(lines, page.edited));
        bindings.Set("shown" + number, there);
        bindings.Set("choice" + number, there && !slider);
        bindings.Set("arrows" + number, there && row.kind == RowKind::Choice);
        bindings.Set("range" + number, there && slider);
        const double share = slider ? (page.edited.*row.range.value - row.range.minimum) / (row.range.maximum - row.range.minimum) : 0.0;
        bindings.Set("share" + number, std::clamp(share, 0.0, 1.0));
    }
    return bindings;
}

// Put anew, the page has the focus on its first row (its document's default).
void PutPage(const present::UiLines& lines, PageRoots& roots, const SettingsPage& page) {
    PutPageRoot(roots, page.root, page.document, "settings", Shown(lines, page, 0), page.camera);
}

// ---- What the player does. The page says to press 適用 again after each change.

void Turn(const present::UiLines& lines, SettingsPage& page, const std::size_t at, const int direction) {
    const SettingsRow& row = RowsOf(page.tab)[at];
    if (row.kind == RowKind::Slider) {
        double& value = page.edited.*row.range.value;
        // One past the range (a file written by hand) does not come back by a step further out.
        const bool atEnd = direction > 0 ? value >= row.range.maximum : value <= row.range.minimum;
        if (!atEnd) value = OnStep(row.range, value + direction * row.range.step);
    } else {
        row.turn(page.edited, direction);
    }
    page.status = Tell(lines, UiLine::SettingsPick);
}

void Slide(const present::UiLines& lines, SettingsPage& page, const std::size_t at, const double share) {
    const SettingsRow& row = RowsOf(page.tab)[at];
    if (row.kind != RowKind::Slider) return;
    page.edited.*row.range.value = OnStep(row.range, row.range.minimum + share * (row.range.maximum - row.range.minimum));
    page.status = Tell(lines, UiLine::SettingsPick);
}

// The tab the player sees, back to what a new player has; in force once applied, as any change.
void RestoreTab(const present::UiLines& lines, SettingsPage& page) {
    const ClientSettings defaults;
    for (const SettingsRow& row : RowsOf(page.tab)) row.restore(page.edited, defaults);
    page.status = Tell(lines, UiLine::SettingsPick);
}

// The choice starts from the settings in force, the window's mode as the window has it (the player may have changed it:
// macOS's green button).
K::SystemResult EnterSettings(K::Res<ClientSettings> settings, K::Res<W::WindowState> window, K::Res<InterfaceLines> lines,
                              K::ResMut<SettingsPage> page, PageRoots roots) {
    page->edited = *settings;
    if (window->known) page->edited.window = window->mode;
    page->tab = SettingsTab::Display;
    page->status = Tell(lines->lines, UiLine::SettingsPick);
    page->closing = false;
    page->problem.clear();
    PutPage(lines->lines, roots, page.Read());
    return {};
}

K::SystemResult ExitSettings(K::Res<SettingsPage> page, PageRoots roots) {
    TakePageRoot(roots, page->root);
    return {};
}

K::SystemResult CloseUnshown(K::Res<WA::AssetView> assets, K::Query<K::Read<Ui::UiRootState>> states, K::Res<InterfaceLines> lines,
                             K::ResMut<SettingsPage> page) {
    const Ui::UiRootState* state = states.Get<Ui::UiRootState>(page.Read().root);
    std::string why;
    if (assets->State(page.Read().document) == A::AssetState::Failed) {
        const A::AssetLoadFailure* failure = assets->Failure(page.Read().document);
        why = failure != nullptr ? Base::Describe(*failure) : "its document did not load";
    } else if (state != nullptr && state->failure) {
        why = Base::Describe(*state->failure);
    } else {
        return {};
    }
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the settings page cannot be shown: " + why);
    page->problem = Tell(lines->lines, UiLine::SettingsNotShown);
    page->closing = true;
    return {};
}

// 適用 puts the choice in force (the window: window's ResizeWindow, the physical size at its scale, and SetWindowMode;
// VSync: the Render World's Presentation, CopyPresentation; the mouse: ReadControls; the volume and the
// picture: SettingsInForce.hpp; the developer mode: the game screen's console, DeveloperConsole.hpp, and from the next
// start what it records, DeveloperMode.hpp) and saves it.
void Apply(const present::UiLines& lines, SettingsPage& page, ClientSettings& settings, const SettingsFile& file, const WindowFit& fit,
           K::MessageWriter<W::ResizeWindow>& resize, K::MessageWriter<W::SetWindowMode>& mode) {
    // Sent each time (the same size again is harmless, and the window may not be at it: the OS clamps it); in logical
    // pixels at the window's scale factor.
    resize.Send(W::ResizeWindow{WindowSizeFor(page.edited.resolution, fit.scale)});
    mode.Send(W::SetWindowMode{page.edited.window});
    const bool records = page.edited.developerMode && !settings.developerMode;
    settings = page.edited;
    if (auto saved = SaveSettingsFile(file, page.edited); !saved) {
        page.status = Tell(lines, UiLine::SettingsAppliedNotSaved, {{"why", Base::Describe(saved.error())}});
    } else if (records && !page.developerNote.empty()) {
        page.status = page.developerNote;
    } else {
        page.status = Tell(lines, *saved ? UiLine::SettingsAppliedSaved : UiLine::SettingsAppliedNowhere);
    }
}

// The left and right keys are the page's on every row, also on a slider the pointer gave the focus: world_ui moves that
// one too, by the document's step, far less than half of any setting's, so it stays where it is until Turn.
K::SystemResult SettingsActions(K::MessageReader<Ui::UiAction> actions, K::Res<Ui::UiInput> input, K::Res<I::ButtonInput<I::KeyCode>> keys,
                                K::Query<K::Read<Ui::UiRootState>> states, K::Query<K::Write<Ui::UiBindings>> shown, K::Res<SettingsFile> file,
                                K::Res<WindowFit> fit, K::Res<InterfaceLines> interfaceLines, K::ResMut<SettingsPage> state, K::ResMut<ClientSettings> settings,
                                K::MessageWriter<W::ResizeWindow> resize, K::MessageWriter<W::SetWindowMode> mode, PageRoots roots) {
    const Ui::UiRootState* root = states.Get<Ui::UiRootState>(state.Read().root);
    // Nothing the player could see to change.
    if (root == nullptr || !root->shown) return {};
    const present::UiLines& lines = interfaceLines->lines;
    SettingsPage& page = state.Get();
    // What is pressed is of the tab shown, whichever is next.
    SettingsTab next = page.tab;
    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        const std::optional<std::size_t> row = RowOf(page.tab, action->element);
        for (std::size_t tab = 0; tab < kTabs.size(); ++tab) {
            if (id == kTabs[tab].action) next = static_cast<SettingsTab>(tab);
        }
        // A slider's row takes the focus by a press, and nothing else.
        if (id == "pvp.settings_row" && row && RowsOf(page.tab)[*row].kind != RowKind::Slider) Turn(lines, page, *row, 1);
        if (id == "pvp.settings_next" && row) Turn(lines, page, *row, 1);
        if (id == "pvp.settings_prev" && row) Turn(lines, page, *row, -1);
        if (id == "pvp.settings_slider" && row) Slide(lines, page, *row, std::get<double>(action->payload));
        if (id == "pvp.settings_defaults") RestoreTab(lines, page);
        if (id == "pvp.apply") Apply(lines, page, settings.Get(), *file, *fit, resize, mode);
        if (id == "pvp.settings_back") page.closing = true;
    }
    const std::optional<std::size_t> focused = FocusedRow(page.tab, *root);
    const int turned = static_cast<int>(input->adjustNextPressed) - static_cast<int>(input->adjustPreviousPressed);
    if (turned != 0 && focused && RowsOf(page.tab)[*focused].kind != RowKind::Switch) Turn(lines, page, *focused, turned);
    if (keys->JustPressed(kPreviousTabKey.key)) next = Beside(next, -1);
    if (keys->JustPressed(kNextTabKey.key)) next = Beside(next, 1);
    if (page.closing) return {};
    if (next != page.tab) {
        page.tab = next;
        // The page put again: the focus is world_ui's to give.
        PutPage(lines, roots, page);
        return {};
    }
    Ui::UiBindings now = Shown(lines, page, focused);
    if (auto bindings = shown.GetMut<Ui::UiBindings>(page.root); bindings && bindings.Read().values != now.values) bindings.Get() = std::move(now);
    return {};
}

} // namespace

void BuildSettingsPage(O::WorldSetup& setup, std::string enter, std::string exit, const K::ConditionRef& shown) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SettingsPage>({.name = "object_fps_pvp.SettingsPage"});
    r.AddSystem<&EnterSettings>(OnState("object_fps_pvp.EnterSettings", enter));
    r.AddSystem<&ExitSettings>(OnState("object_fps_pvp.ExitSettings", exit));
    r.AddSystem<&CloseUnshown>(InUpdate(std::string(CloseUnshownSettingsSystem::kName), {}, {shown}));
    r.AddSystem<&SettingsActions>(InUpdate(std::string(SettingsActionsSystem::kName), {CloseUnshownSettingsSystem{}}, {shown}));
}

void PlaceSettingsPage(K::World& world, const K::EntityId root, const K::EntityId camera, const bool overGame,
                       std::string developerNote) {
    SettingsPage page;
    page.document = world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.settings"));
    page.root = root;
    page.camera = camera;
    page.overGame = overGame;
    page.developerNote = std::move(developerNote);
    world.SetResource(std::move(page));
}

} // namespace object_fps_pvp::client
