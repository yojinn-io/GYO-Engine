// Which of the HUD's blocks show (client/HudView.hpp, DecideHud), a cell of the design's two tables each: by the page
// open and by what the player is doing; and what its shapes paint (client/HudShapes.hpp). What the running Client draws
// of it is in ClientTests.cpp ("client: hud: ...").
#include <doctest/doctest.h>

#include "client/HudShapes.hpp"
#include "client/HudView.hpp"
#include "object_fps_pvp/present/Hud.hpp"

#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::client;

namespace {

// The game played: loaded, connected, alive, on a leg with a limit.
HudMoment Playing() { return {.covered = true, .connected = true, .there = true, .alive = true, .timed = true}; }

// The blocks that show, a letter each: Time, Health, Effects, Quick slot, Weapons, crossHair (X), hit Marker, hUrt, Card, Names,
// Skip; then the status's name.
std::string Blocks(const HudMoment& moment) {
    const HudShown shown = DecideHud(moment);
    std::string out;
    for (const auto& [on, letter] : std::vector<std::pair<bool, char>>{{shown.time, 'T'}, {shown.health, 'H'}, {shown.effects, 'E'}, {shown.quick, 'Q'}, {shown.weapons, 'W'}, {shown.crosshair, 'X'},
                                                                      {shown.hitMarker, 'M'}, {shown.hurt, 'U'}, {shown.card, 'C'}, {shown.names, 'N'},
                                                                      {shown.skip, 'S'}}) {
        if (on) out += letter;
    }
    switch (shown.status) {
    case HudStatus::None: break;
    case HudStatus::Mismatch: out += " mismatch"; break;
    case HudStatus::Connecting: out += " connecting"; break;
    case HudStatus::Joining: out += " joining"; break;
    case HudStatus::Respawn: out += " respawn"; break;
    case HudStatus::Over: out += " over"; break;
    }
    return out;
}

// A file of the shipped content's ui folder.
std::string Shipped(const char* name) {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/" + name, std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;

// What a shape whose indices are wrong paints, everywhere: no colour of the game's and not clear, so each check of it
// fails. Not a REQUIRE in Painted: one that fails within a CHECK's expression locks doctest up, and the run times out.
constexpr R::Color8 kBroken{1, 2, 3, 4};

// What a shape paints at a point: the last of its triangles that shows there, the alpha as it runs between the corners
// (none: clear). The corners alone do not say it: a shape without its triangles has every one of them.
R::Color8 Painted(const R::Shape2d& shape, const Math::Vec2 at) {
    if (shape.indices.size() % 3 != 0 || std::ranges::any_of(shape.indices, [&](const std::uint32_t i) { return i >= shape.vertices.size(); })) return kBroken;
    const auto cross = [](const Math::Vec2 a, const Math::Vec2 b) { return a.x * b.y - a.y * b.x; };
    R::Color8 painted{0, 0, 0, 0};
    for (std::size_t i = 0; i < shape.indices.size(); i += 3) {
        const R::Vertex2D& a = shape.vertices[shape.indices[i]];
        const R::Vertex2D& b = shape.vertices[shape.indices[i + 1]];
        const R::Vertex2D& c = shape.vertices[shape.indices[i + 2]];
        const float area = cross(b.position - a.position, c.position - a.position);
        if (std::abs(area) < 1.0e-6F) continue;
        const float ofB = cross(at - a.position, c.position - a.position) / area;
        const float ofC = cross(b.position - a.position, at - a.position) / area;
        const float ofA = 1.0F - ofB - ofC;
        if (std::min({ofA, ofB, ofC}) < -1.0e-3F) continue;
        const float alpha = ofA * static_cast<float>(a.color.a) + ofB * static_cast<float>(b.color.a) + ofC * static_cast<float>(c.color.a);
        if (alpha >= 0.5F) painted = {a.color.r, a.color.g, a.color.b, static_cast<std::uint8_t>(std::lround(std::min(alpha, 255.0F)))};
    }
    return painted;
}
// Of a colour at this alpha, half: where a shape ends, in the middle of the unit it fades out over.
bool HalfOf(const R::Color8 painted, const R::Color8 solid) {
    return painted.r == solid.r && painted.g == solid.g && painted.b == solid.b && std::abs(2 * int{painted.a} - int{solid.a}) <= 24;
}
// So far out from the crosshair, turns of a circle clockwise from the top.
Math::Vec2 Out(const float radius, const float turns) {
    const float angle = turns * 2.0F * std::numbers::pi_v<float>;
    return {radius * std::sin(angle), radius * std::cos(angle)};
}

} // namespace

TEST_CASE("client: hud: each page leaves of it what the design says") {
    for (const auto& [page, blocks] : std::vector<std::pair<GamePage, std::string>>{
             {GamePage::Loading, "THEQWXMUCN"}, {GamePage::Playing, "THEQWXMUCN"}, {GamePage::Console, "THEQWXMUCN"},
             {GamePage::Paused, "HEQWUN"},      {GamePage::Leaving, "THEQWUN"},    {GamePage::Talk, "THEQWUN"},
             {GamePage::Shop, "THEQWUN"},       {GamePage::Settings, ""},        {GamePage::Inventory, ""},
             {GamePage::Stash, ""},           {GamePage::Round, ""},           {GamePage::Waiting, ""},
             {GamePage::WaitingLeave, ""},    {GamePage::TimeUp, ""}}) {
        CAPTURE(static_cast<int>(page));
        HudMoment moment = Playing();
        moment.page = page;
        CHECK_MESSAGE(Blocks(moment) == blocks, "[pvp-hud-page] " << Blocks(moment));
        CHECK_MESSAGE(DecideHud(moment).shapes == !blocks.empty(), "[pvp-hud-page-shapes]");
    }
}

TEST_CASE("client: hud: what the player is doing leaves of it what the design says") {
    const auto with = [](const auto& change) {
        HudMoment moment = Playing();
        change(moment);
        return Blocks(moment);
    };
    CHECK_MESSAGE(with([](HudMoment& m) { m.covered = false; }).empty(), "[pvp-hud-covered] nothing before the loading screen covers the game");
    CHECK_MESSAGE(with([](HudMoment& m) { m.timed = false; }) == "HEQWXMUCN", "[pvp-hud-no-limit]");
    // The cutscene: its skip alone, once it is offered.
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = true; }).empty(), "[pvp-hud-cutscene]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = m.skipOffered = true; }) == "S", "[pvp-hud-cutscene]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.skipOffered = true; }) == "THEQWXMUCN", "[pvp-hud-cutscene] no skip without one");
    CHECK_MESSAGE(with([](HudMoment& m) { m.cutscene = m.skipOffered = true; m.page = GamePage::Settings; }).empty(), "[pvp-hud-cutscene] a page that hides the HUD hides its skip");
    for (const GamePage page : {GamePage::Paused, GamePage::Leaving}) {
        CHECK_MESSAGE(with([page](HudMoment& m) { m.cutscene = m.skipOffered = true; m.page = page; }).empty(), "[pvp-hud-cutscene-paused] the key skips nothing there");
    }
    // The connection ended: nothing, not that it connects (the leave's confirmation may stay open over the game).
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; m.ended = true; }).empty(), "[pvp-hud-ended]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; m.ended = true; m.page = GamePage::Leaving; }).empty(), "[pvp-hud-ended]");
    // Not in the game: why, alone.
    CHECK_MESSAGE(with([](HudMoment& m) { m.mismatch = true; }) == " mismatch", "[pvp-hud-status-alone] the content is not the Match's");
    CHECK_MESSAGE(with([](HudMoment& m) { m.connected = false; }) == " connecting", "[pvp-hud-status-alone] connecting, though the player is still shown");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; }) == " joining", "[pvp-hud-status-alone] joining");
    CHECK_MESSAGE(with([](HudMoment& m) { m.there = m.alive = false; m.settled = true; }).empty(), "[pvp-hud-status-alone] settled: the Waiting page says it");
    // Dead: that, and the time.
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.respawns = true; }) == "T respawn", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; }) == "T over", "[pvp-hud-dead]");
    CHECK_MESSAGE(with([](HudMoment& m) { m.alive = false; m.page = GamePage::Paused; }) == " over", "[pvp-hud-dead] the pause says the time itself");
}

// Two files have a corner between them: its rows are in hud.json, and each is a share of the corner in pvp_hud.json. They
// agree when the rows there can be are the corner's height.
namespace {
namespace Ui = GYO::Engine::Ui;

Ui::UiElement ShippedElement(const std::string& id) {
    const auto document = Ui::UiDocumentCodec::Parse(Shipped("pvp_hud.json"));
    REQUIRE(document.has_value());
    const Ui::UiElement* corner = nullptr;
    const auto find = [&](const auto& self, const std::vector<Ui::UiElement>& elements) -> void {
        for (const Ui::UiElement& element : elements) {
            if (element.id == id) corner = &element;
            self(self, element.children);
        }
    };
    for (const Ui::UiCanvas& canvas : document->canvases) find(find, canvas.children);
    REQUIRE(corner != nullptr);
    return *corner;
}
float CornerHeight(const std::string& id) { return ShippedElement(id).rect.sizeDelta.y; }
} // namespace

TEST_CASE("client: hud: the weapons' two rows, and the effects' with the one that counts the rest, are as high together as their corners in the document") {
    std::string error;
    const auto settings = object_fps_pvp::present::ParseHudSettings(Shipped("hud.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    CHECK_MESSAGE(settings->weapons->heldRow + settings->weapons->otherRow == doctest::Approx(CornerHeight("weapons_corner")), "[pvp-hud-weapon-rows]");
    // A row of the effects is 36 high in the design.
    CHECK_MESSAGE(static_cast<float>(settings->effects->mostRows + 1) * 36.0F == doctest::Approx(CornerHeight("effects_corner")), "[pvp-hud-effect-rows]");
    // More than the list lays out would leave out the last, the bad ones next to the HP.
    CHECK_MESSAGE(ShippedElement("effect_rows").maxItems == settings->effects->mostRows + 1, "[pvp-hud-effect-rows]");
}

TEST_CASE("client: hud: the shapes around the crosshair and the labels' plates paint what they are, half as strong where they end") {
    namespace present = object_fps_pvp::present;
    std::string error;
    const auto hits = present::ParseHitFeedbackSettings(Shipped("hit_feedback.json"), error);
    REQUIRE_MESSAGE((hits && hits->hitMarker && hits->direction && hits->flash), error);
    const auto card = present::ParseFocusCardSettings(Shipped("focus_card.json"), error);
    REQUIRE_MESSAGE((card && card->ring), error);
    const auto overhead = present::ParseOverheadSettings(Shipped("overhead.json"), error);
    REQUIRE_MESSAGE((overhead && overhead->label && overhead->label->bar), error);
    // The hit marker: half way along each stroke, its colour; to either side, where its dark edge ends.
    const auto& marker = *hits->hitMarker;
    const R::Shape2d strokes = HitMarkerShape(marker, {1.0F, false, false});
    CHECK_MESSAGE(Painted(strokes, {}).a == 0, "[pvp-hud-marker-painted] not at the crosshair");
    for (const float turns : {0.125F, 0.375F, 0.625F, 0.875F}) {
        CAPTURE(turns);
        const Math::Vec2 middle = Out((marker.fromPixels + marker.toPixels) * 0.5F, turns);
        const Math::Vec2 side = Out(marker.widthPixels * 0.5F + marker.edgePixels, turns + 0.25F);
        CHECK_MESSAGE(Painted(strokes, middle) == Ink(marker.color, 1.0F), "[pvp-hud-marker-painted]");
        CHECK_MESSAGE((HalfOf(Painted(strokes, middle + side), Ink(marker.edgeColor, 1.0F)) && HalfOf(Painted(strokes, middle - side), Ink(marker.edgeColor, 1.0F))),
                      "[pvp-hud-marker-fade] " << int{Painted(strokes, middle + side).a} << ", " << int{Painted(strokes, middle - side).a});
    }
    // The ring half done: the first half in its colour, the other its rest; nothing inside it nor outside.
    const auto& look = *card->ring;
    const R::Shape2d ring = ProgressRing(look, look.holdColor, 0.5F);
    const float band = look.widthPixels * 0.5F + look.edgePixels;
    for (const float turns : {0.125F, 0.25F, 0.375F, 0.625F, 0.75F, 0.875F}) {
        CAPTURE(turns);
        CHECK_MESSAGE(Painted(ring, Out(look.radiusPixels, turns)) == (turns < 0.5F ? Ink(look.holdColor, 1.0F) : Ink(look.restColor, look.restAlpha)), "[pvp-hud-ring-painted]");
        CHECK_MESSAGE((Painted(ring, Out(look.radiusPixels - band - 2.0F, turns)).a == 0 && Painted(ring, Out(look.radiusPixels + band + 2.0F, turns)).a == 0),
                      "[pvp-hud-ring-painted] the ring alone");
        CHECK_MESSAGE((HalfOf(Painted(ring, Out(look.radiusPixels - band, turns)), Ink(look.edgeColor, look.edgeAlpha)) &&
                       HalfOf(Painted(ring, Out(look.radiusPixels + band, turns)), Ink(look.edgeColor, look.edgeAlpha))), "[pvp-hud-ring-fade]");
    }
    // A hit from the right, from the left and from straight behind (the sample's bearing is within half a turn either way):
    // its arc there, as long as its settings say, its ends fading out past that; nothing elsewhere.
    const auto& arc = *hits->direction;
    constexpr float kTurn = 2.0F * std::numbers::pi_v<float>;
    const float half = arc.arcRadians / kTurn * 0.5F;
    const float fade = 0.25F / arc.radiusPixels / kTurn;  // half way through the end's half unit
    for (const float from : {0.25F, -0.25F, 0.5F}) {
        CAPTURE(from);
        const R::Shape2d arcs = HitArcs(arc, std::vector{present::HitFeedbackSample::Direction{from * kTurn, 1.0F}});
        CHECK_MESSAGE(Painted(arcs, Out(arc.radiusPixels, from)) == Ink(arc.color, 1.0F), "[pvp-hud-arc-painted]");
        CHECK_MESSAGE(Painted(arcs, Out(arc.radiusPixels, from + 0.5F)).a == 0, "[pvp-hud-arc-painted] not across from it");
        for (const float side : {-1.0F, 1.0F}) {
            CHECK_MESSAGE(Painted(arcs, Out(arc.radiusPixels, from + side * half * 0.8F)) == Ink(arc.color, 1.0F), "[pvp-hud-arc-painted] " << side);
            CHECK_MESSAGE(HalfOf(Painted(arcs, Out(arc.radiusPixels, from + side * (half + fade))), Ink(arc.color, 1.0F)), "[pvp-hud-arc-ends] " << side);
            CHECK_MESSAGE(Painted(arcs, Out(arc.radiusPixels, from + side * half * 1.2F)).a == 0, "[pvp-hud-arc-painted] past its end " << side);
        }
    }
    // A label's plate under a name and a bar.
    const LabelPlaces places = PlaceLabel(*overhead->label, Math::Vec2{80.0F, 20.0F}, true);
    const R::Shape2d plate = LabelPlate(overhead->label->plate, places, 1.0F);
    const Math::Vec2 left{places.plate.x, places.plate.y + places.plate.height * 0.5F};
    const R::Color8 solid = Ink(overhead->label->plate.color, overhead->label->plate.alpha);
    CHECK_MESSAGE(Painted(plate, left + Math::Vec2{places.plate.width * 0.5F, 0.0F}) == solid, "[pvp-hud-label-painted]");
    CHECK_MESSAGE((HalfOf(Painted(plate, left), solid) && Painted(plate, left - Math::Vec2{2.0F, 0.0F}).a == 0), "[pvp-hud-label-painted] its edge, and past it");
    // The red of a hit: strong in the picture's corners, none within its clear share.
    const R::Shape2d red = RedEdge({.alpha = 1.0F, .clearShare = hits->flash->clearShare, .color = hits->flash->color}, {1920.0F, 1080.0F});
    for (const Math::Vec2 corner : {Math::Vec2{950.0F, 530.0F}, Math::Vec2{-950.0F, 530.0F}, Math::Vec2{-950.0F, -530.0F}, Math::Vec2{950.0F, -530.0F}}) {
        CHECK_MESSAGE((Painted(red, corner).a > 200 && Painted(red, corner * 0.5F).a == 0), "[pvp-hud-edge-painted]");
    }
}
