// A root none of whose inputs changed keeps its layout and draw list (Design Invariant UI-20; docs/architecture/target/v2/
// ui-reuse-unchanged-declaration.zh-Hant.md, section 6). Two Worlds take the same operations; in one a System of the test
// says in every Update that no root was shown, which makes everything anew. After every frame both show the same, field
// by field; that a picture was kept is told by a mark the test left at its end. Tags are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/world_asset/AssetRequests.hpp"

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace {

namespace K = GYO::Kernel;
namespace Ui = GYO::Engine::Ui;
using namespace GYO::Test::UiSupport;
using Camera = GYO::Engine::Camera::Camera;
using FontData = GYO::Engine::Text::FontData;
using Kind = Ui::UiTextInputKind;
using World = K::ExclusiveWorld<>;

constexpr K::EntityId kCamera = 1;
constexpr K::EntityId kRoot = UiWorld::kRoot;
constexpr K::EntityId kOther = 3;

// An element's rect; fit: as wide as its content.
std::string At(const int x, const int y, const int width, const bool fit = false) {
    return R"("rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [)" + std::to_string(x) +
           ", " + std::to_string(y) + "], \"size_delta\": [" + std::to_string(width) + ", 20]" +
           (fit ? R"(, "fit_content": [true, false]}, )" : "}, ");
}
const std::string kLook = R"("background": {"normal": "n", "focused": "f", "pressed": "r", "hovered": "g"}, )";

// The panel is as wide as the text "hp" in it; "red" and "green" have no elements; the picture is the one "icon" names.
const std::string kPage = R"({"schema": "gyo.ui", "version": 11, "design_canvas": {"size": [200, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui", "colors": {"r": "#FF0000", "g": "#00FF00", "n": "#202020", "f": "#404040"},
  "actions": [{"id": "act", "payload": "none"}, {"id": "rename", "payload": "string"}],
  "bindings": [{"id": "hp", "type": "string"}, {"id": "name", "type": "string"}, {"id": "icon", "type": "string"},
               {"id": "items", "type": "list<object>", "item_fields": {"label": "string"}}],
  "canvases": [{"id": "red", "backdrop_color": "r", "focus_order": [], "children": []},
    {"id": "green", "backdrop_color": "g", "focus_order": [], "children": []},
    {"id": "main", "backdrop_color": "n", "default_focus": "one", "focus_order": ["one", "field"], "children": [
      {"type": "panel", "id": "badge", "color": {"color": "r"}, )" + At(100, 0, 0, true) + R"("children": [
        {"type": "text", "id": "hp", )" + At(0, 0, 0, true) + R"("text": {"binding": "hp"}}]},
      {"type": "container", "id": "holder", "children": [
        {"type": "text", "id": "only", )" + At(100, 20, 60) + R"("text": {"literal": "only"}}]},
      {"type": "button", "id": "one", )" + At(0, 0, 40) + kLook + R"("text": {"literal": "one"}, "action": "act"},
      {"type": "button", "id": "two", )" + At(50, 0, 40) + kLook + R"("text": {"literal": "two"}, "action": "act"},
      {"type": "text_field", "id": "field", )" + At(0, 40, 90) + kLook + R"("binding": "name", "max_length": 16, "action": "rename"},
      {"type": "fixed_step_list", "id": "list", )" + At(100, 40, 90) + R"("binding": "items", "max_items": 4, "item_step": [0, 10],
       "template": [{"type": "text", "id": "label", "text": {"item_field": "label"}}]},
      {"type": "image", "id": "picture", )" + At(0, 70, 20) + R"("texture_asset": {"binding": "icon"}}]}]})";

Ui::UiList Items(const std::vector<std::string>& labels) {
    Ui::UiList list;
    for (const std::string& label : labels) list.items.push_back({{{"label", label}}});
    return list;
}
Ui::UiBindingTable Values(const std::string& hp) {
    return {{"hp", hp}, {"name", std::string("ab")}, {"icon", std::string()}, {"items", Items({"x", "y"})}};
}
Ui::UiBindings Bindings(const std::string& hp) {
    const Ui::UiBindingTable values = Values(hp);
    return {{values.begin(), values.end()}};
}

// Values of four-byte fields only (rects, quads, glyphs): no padding.
template <class T>
bool Same(const T& a, const T& b) {
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}
bool Same(const Ui::UiDrawCommand& a, const Ui::UiDrawCommand& b) {
    if (const auto* quad = std::get_if<Ui::UiQuadDraw>(&a)) return b.index() == a.index() && Same(*quad, std::get<Ui::UiQuadDraw>(b));
    if (const auto* image = std::get_if<Ui::UiImageDraw>(&a)) {
        const auto* other = std::get_if<Ui::UiImageDraw>(&b);
        return other != nullptr && image->textureAsset == other->textureAsset && Same(image->rect, other->rect) && Same(image->clip, other->clip);
    }
    const auto* glyph = std::get_if<Ui::UiGlyphDraw>(&a);  // the page draws nothing else
    return glyph != nullptr && b.index() == a.index() && Same(*glyph, std::get<Ui::UiGlyphDraw>(b));
}

K::EntityId NodeOf(UiWorld& ui, const std::string_view id) {
    const auto node = ui.State().Node(id);
    REQUIRE(node.has_value());
    return *node;
}

class Pair final {
public:
    explicit Pair(const bool oneStage = false, const bool font = true, const bool other = false)
        : ui(Make(oneStage, font)), anew_(Make(oneStage, font)) {
        InUpdate({});
        if (other) Both([](UiWorld& world) { AddOther(world, Parse(kPage)); });
    }

    template <class F>
    void Both(F&& change) {
        change(ui);
        change(anew_);
    }
    // change in the Update of every frame until another takes its place.
    void InUpdate(const UiWorld::Hook& change) {
        ui.World().ResourceMut<UiWorld::Hooks>()->update = change;
        anew_.World().ResourceMut<UiWorld::Hooks>()->update = [change](World& world) {
            if (change) change(world);
            for (const K::EntityId id : {kRoot, kOther}) {
                static_cast<void>(world.Modify<Ui::UiRootState>(id, [](Ui::UiRootState& state) { state.shown = false; }));
            }
        };
    }
    // One frame of both, after which both show the same; whether root kept its picture.
    [[nodiscard]] bool Keeps(const std::string& tag, const K::EntityId root = kRoot, const Ui::UiInput& input = {}) {
        const Ui::UiQuadDraw mark{{}, {-1.0F, 0.0F, 0.0F, 0.0F}, {}};
        for (const K::EntityId id : {kRoot, kOther}) {
            Both([&](UiWorld& world) {
                if (auto* state = world.World().GetMut<Ui::UiRootState>(id)) state->drawList.commands.emplace_back(mark);
            });
            // A mark the layout takes away: Compare finds it when the other World is not laid out anew.
            if (auto* state = anew_.World().GetMut<Ui::UiRootState>(id)) state->skipped.push_back({"mark", {}, {Ui::UiFailureCode::RuntimeState, "mark"}});
        }
        Both([&](UiWorld& world) { static_cast<void>(world.Update(input, values)); });
        const auto marked = [&mark](UiWorld& world, const K::EntityId id) {
            auto* state = world.World().GetMut<Ui::UiRootState>(id);
            if (state == nullptr || state->drawList.commands.empty() || !Same(state->drawList.commands.back(), mark)) return false;
            state->drawList.commands.pop_back();
            return true;
        };
        const bool keeps = marked(ui, root);
        static_cast<void>(marked(ui, root == kRoot ? kOther : kRoot));
        CHECK_MESSAGE((!marked(anew_, kRoot) && !marked(anew_, kOther)), "[ui-reuse-shown] a root not shown is drawn anew");
        if (compares) Compare(tag);
        return keeps;
    }
    // Nothing changes: the picture is kept, from the third frame at the latest.
    void Settle(const K::EntityId root = kRoot) {
        for (int i = 0; i < 2; ++i) static_cast<void>(Keeps("[ui-reuse-settle]", root));
        REQUIRE_MESSAGE(Keeps("[ui-reuse-settle]", root), "[ui-reuse-unchanged] nothing changed");
    }
    // Kept before the change, drawn anew in the first frame after it, kept again.
    template <class F>
    void Changes(const std::string& tag, F&& change, const K::EntityId root = kRoot, const Ui::UiInput& input = {}) {
        Settle(root);
        Both(change);
        CHECK_MESSAGE(!Keeps(tag, root, input), tag);
        CHECK_MESSAGE(Keeps(tag, root), tag, " drawn anew once");
    }

    // A second root over the first showing document; its bindings are written only here.
    static void AddOther(UiWorld& world, Ui::UiDocumentRef document) {
        world.World().Insert(kOther, Ui::UiRoot{std::move(document), "main", std::nullopt, 1, false, {}});
        world.World().Insert(kOther, Ui::UiRootState{});
        world.World().Insert(kOther, Bindings("7"));
    }

    // The first root's, written again before every frame.
    Ui::UiBindingTable values = Values("100");
    bool compares = true;
    UiWorld ui;

private:
    static UiWorld Make(const bool oneStage, const bool font) {
        return {Parse(kPage), "main", {200.0F, 100.0F}, font ? TextWithFont() : Ui::UiText{}, nullptr, oneStage};
    }
    void Compare(const std::string& tag) {
        K::World& a = ui.World();
        K::World& b = anew_.World();
        REQUIRE(std::ranges::equal(a.Entities(), b.Entities()));
        for (const K::EntityId id : a.Entities()) {
            const auto* at = a.Get<Ui::UiComputedNode>(id);
            const auto* made = b.Get<Ui::UiComputedNode>(id);
            if (at != nullptr && made != nullptr) {
                CHECK_MESSAGE((at->shown == made->shown && at->drawOrder == made->drawOrder && at->radiusPixels == made->radiusPixels &&
                               Same(at->boundsPixels, made->boundsPixels) && Same(at->clipPixels, made->clipPixels)),
                              tag, " UiComputedNode of ", id);
                CHECK_MESSAGE(*a.Get<Ui::UiNodeReads>(id) == *b.Get<Ui::UiNodeReads>(id), tag, " UiNodeReads of ", id);
            }
            const auto* is = a.Get<Ui::UiRootState>(id);
            const auto* want = b.Get<Ui::UiRootState>(id);
            if (is == nullptr) continue;
            CHECK_MESSAGE(std::ranges::equal(is->drawList.commands, want->drawList.commands,
                                             [](const auto& x, const auto& y) { return Same(x, y); }), tag, " draw list of ", id);
            CHECK_MESSAGE((is->shown == want->shown && is->stack == want->stack && is->focused == want->focused && is->activated == want->activated &&
                           is->failure.has_value() == want->failure.has_value() && is->editArea.has_value() == want->editArea.has_value()), tag, " state of ", id);
            CHECK_MESSAGE(std::ranges::equal(is->skipped, want->skipped, [](const auto& x, const auto& y) {
                return x.id == y.id && x.listItemIndex == y.listItemIndex && x.failure.message == y.failure.message;
            }), tag, " skipped of ", id);
        }
    }

    UiWorld anew_;
};

const Ui::UiInput kNext{{}, false, true};
const Ui::UiInput kEnter{{}, false, false, false, false, true};

} // namespace

TEST_CASE("ui_reuse: L1 the document and the canvas; what is kept of a root does not outlive what it shows") {
    Pair pair(false, true, true);
    pair.Changes("[ui-reuse-document]", [](UiWorld& ui) { ui.Show(Replace(kPage, "\"only\"}", "\"else\"}")); });
    pair.Changes("[ui-reuse-canvas]", [](UiWorld& ui) { ui.Activate("red"); });
    // No element in either: only the canvas, then only the document, tells.
    pair.Changes("[ui-reuse-canvas]", [](UiWorld& ui) { ui.Activate("green"); });
    pair.Changes("[ui-reuse-document]", [](UiWorld& ui) { ui.Show(Replace(kPage, "#00FF00", "#0000FF")); });
    const std::weak_ptr<const Ui::UiDocument> old = pair.ui.World().Get<Ui::UiRootState>(kOther)->spawnedDocument;
    pair.Both([](UiWorld& ui) { ui.World().Despawn(kOther); });
    static_cast<void>(pair.Keeps("[ui-reuse-root-gone]"));
    CHECK_MESSAGE(old.expired(), "[ui-reuse-root-gone]");
}

TEST_CASE("ui_reuse: L2 the bindings by value: the same ones written every frame change nothing") {
    Pair pair(false, true, true);
    pair.Changes("[ui-reuse-binding]", [&pair](UiWorld&) { pair.values["hp"] = std::string("99"); });
    for (const Ui::UiList& items : {Items({"x", "z"}), Items({"x", "z", "w"}), Items({"x"}), Items({})}) {
        pair.Changes("[ui-reuse-binding]", [&](UiWorld&) { pair.values["items"] = items; });
    }
    // In Update, between the two syncs; then the component removed.
    pair.Settle(kOther);
    Ui::UiBindings more = Bindings("6");
    more.Set("items", Items({"x", "y", "z"}));
    pair.InUpdate([more](World& world) { static_cast<void>(world.Insert(kOther, more)); });
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-binding-update]", kOther), "[ui-reuse-binding-update]");
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-binding-update]", kOther), "[ui-reuse-binding-update] the rows it added are laid out once");
    // After both syncs.
    more.Set("hp", std::string("5"));
    pair.Both([&more](UiWorld& ui) {
        ui.World().ResourceMut<UiWorld::Hooks>()->beforeLayout = [more](World& world) { static_cast<void>(world.Insert(kOther, more)); };
    });
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-binding-late]", kOther), "[ui-reuse-binding-late]");
    pair.Both([](UiWorld& ui) { ui.World().ResourceMut<UiWorld::Hooks>()->beforeLayout = {}; });
    pair.InUpdate({});
    pair.Changes("[ui-reuse-binding-removed]", [](UiWorld& ui) { ui.World().Remove<Ui::UiBindings>(kOther); }, kOther);
}

TEST_CASE("ui_reuse: L2 a picture's id alone, which no layout shows, is drawn anew in the frame it changes") {
    Pair pair;
    // None, one, another (as wide and as high), none again.
    for (const std::string icon : {"icons.one", "icons.two", ""}) {
        pair.Settle();
        pair.values["icon"] = icon;
        CHECK_MESSAGE(!pair.Keeps("[ui-reuse-picture]"), "[ui-reuse-picture] " << icon);
        const auto drawn = All<Ui::UiImageDraw>(pair.ui.State().drawList);
        CHECK_MESSAGE(drawn.size() == (icon.empty() ? 0U : 1U), "[ui-reuse-picture] " << icon);
        for (const Ui::UiImageDraw& image : drawn) {
            CHECK_MESSAGE(image.textureAsset == icon, "[ui-reuse-picture] " << image.textureAsset);
            CHECK_MESSAGE(pair.ui.State().Texture(icon) != nullptr, "[ui-reuse-picture] asked for in that frame");
        }
        CHECK_MESSAGE(pair.Keeps("[ui-reuse-picture]"), "[ui-reuse-picture] drawn anew once");
    }
}

TEST_CASE("ui_reuse: L3 the viewport's size; its place alone keeps the picture and is written") {
    Pair pair;
    pair.Changes("[ui-reuse-viewport]", [](UiWorld& ui) { ui.Resize({400.0F, 100.0F}); });
    const auto place = [](const int x) {
        return [x](UiWorld& ui) { ui.World().GetMut<Camera>(kCamera)->viewport = {{x, 0}, {200, 50}, 0.0F, 1.0F}; };
    };
    pair.Changes("[ui-reuse-viewport]", place(0));
    pair.Both(place(50));
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-viewport-place]"), "[ui-reuse-viewport-place]");
    CHECK(pair.ui.State().viewportPosition.x == 50.0F);
}

TEST_CASE("ui_reuse: L4, C5 a font that arrives, a fallback, another UiText") {
    Pair pair(false, false);
    pair.values["hp"] = std::string("hp ガ");
    // The other root's asset brings the font both read, once loaded; the first root is laid out before it.
    std::vector<GYO::Engine::Asset::Handle<FontData>> held;
    const auto add = [](UiWorld& ui, const std::string_view key, auto value) {
        auto added = ui.World().ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Add(key, std::move(value));
        REQUIRE(added);
        return std::move(added).value();
    };
    pair.Both([&add](UiWorld& ui) {
        const GYO::Engine::Asset::AssetRef<FontData> font(GYO::Engine::Asset::AssetId("+font"));
        Pair::AddOther(ui, add(ui, "page", Ui::UiAsset{Parse(kPage), {{"test.font", font}}, {}}));
    });
    pair.Settle(kOther);
    // The first root was laid out without it: drawn with it now, laid out with it in the next frame.
    pair.Settle();
    pair.Both([&](UiWorld& ui) { held.push_back(add(ui, "font", Font())); });
    for (int i = 0; i < 2; ++i) CHECK_MESSAGE(!pair.Keeps("[ui-reuse-font]"), "[ui-reuse-font]");
    CHECK_FALSE(All<Ui::UiGlyphDraw>(pair.ui.State().drawList).empty());
    pair.Changes("[ui-reuse-font-fallback]", [](UiWorld& ui) { REQUIRE(ui.Text().AddFallbackFont("kana", Font(GYO_UI_TEST_KANA_FONT))); });
    // As many fonts, but others: the texts are of other sizes. Then before the drawing alone: another atlas.
    const auto other = [](const std::string& own, const std::string& fallback) {
        Ui::UiText text = TextWithFont(own);
        REQUIRE(text.AddFallbackFont(fallback, Font(GYO_UI_TEST_KANA_FONT)));
        static_cast<void>(text.Rasterize(*text.Layout(own, 30.0F, "zyx")));
        return text;
    };
    pair.Changes("[ui-reuse-text-replaced]", [&other](UiWorld& ui) { ui.World().SetResource(other("kana", "test.font")); });
    pair.Settle();
    pair.Both([&other](UiWorld& ui) {
        ui.World().ResourceMut<UiWorld::Hooks>()->beforeCompose = [&other](World& world) {
            static_cast<void>(world.SetResource(other("test.font", "kana")));
        };
    });
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-text-replaced]"), "[ui-reuse-text-replaced]");
}

TEST_CASE("ui_reuse: L5 an author's change to the elements' tree") {
    Pair pair(false, true, true);
    pair.Changes("[ui-reuse-tree-removed]", [](UiWorld& ui) { ui.World().Despawn(NodeOf(ui, "hp")); });
    pair.Changes("[ui-reuse-tree-last-child]", [](UiWorld& ui) { ui.World().Remove<K::ChildOf>(NodeOf(ui, "only")); });
    // Removed and put back elsewhere before the frame: as many as there were.
    pair.Changes("[ui-reuse-tree-replaced]", [](UiWorld& ui) {
        Ui::UiNode node = *ui.World().Get<Ui::UiNode>(NodeOf(ui, "one"));
        ui.World().Remove<Ui::UiNode>(NodeOf(ui, "one"));
        auto element = std::make_shared<Ui::UiElement>(*node.element);
        element->rect.position.x += 5.0F;
        node.element = std::move(element);
        ui.World().Insert(NodeOf(ui, "one"), std::move(node));
    });
    const auto rows = [](UiWorld& ui) { return *ui.World().Get<K::Children>(NodeOf(ui, "list"))->begin(); };
    const auto last = [&rows](UiWorld& ui) { return ui.World().Get<K::Children>(rows(ui))->begin()[1]; };
    pair.Changes("[ui-reuse-tree-row]", [&last](UiWorld& ui) { ui.World().Despawn(last(ui)); });
    CHECK_MESSAGE(pair.ui.World().Get<K::Children>(rows(pair.ui))->size() == 2, "[ui-reuse-tree-row]");
    pair.Changes("[ui-reuse-tree-row-index]", [&last](UiWorld& ui) { ui.World().GetMut<Ui::UiListRow>(last(ui))->index = 4; });
    pair.Changes("[ui-reuse-tree-rows]", [&rows](UiWorld& ui) { ui.World().Remove<Ui::UiListItems>(rows(ui)); });
    // Moved to the other root, whose picture then stays while the root it came from changes: laid out still.
    pair.Changes("[ui-reuse-tree-moved]", [](UiWorld& ui) { ui.World().Insert(NodeOf(ui, "two"), K::ChildOf{kOther}); });
    pair.values["name"] = std::string("cd");
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-tree-moved]", kOther), "[ui-reuse-tree-moved]");
    CHECK_MESSAGE(pair.ui.World().Get<Ui::UiComputedNode>(NodeOf(pair.ui, "two"))->shown, "[ui-reuse-tree-moved]");
}

TEST_CASE("ui_reuse: L5, C6 a write to the tree in Update, between the sync and the layout, before the drawing") {
    using Hooks = UiWorld::Hooks;
    for (UiWorld::Hook Hooks::*const at : {&Hooks::update, &Hooks::beforeLayout, &Hooks::beforeCompose}) {
        Pair pair(false, true, true);
        const bool update = at == &Hooks::update;
        const auto frame = [&](const UiWorld::Hook& write) {
            if (update) pair.InUpdate(write);
            else pair.Both([&](UiWorld& ui) { ui.World().ResourceMut<Hooks>()->*at = write; });
            // What is written after the sync looked at the tree is laid out in the next frame, but in the World that
            // makes everything anew: not compared.
            pair.compares = !write || at != &Hooks::beforeLayout;
            return pair.Keeps("[ui-reuse-write]");
        };
        pair.Settle();
        CHECK_MESSAGE(!frame([one = NodeOf(pair.ui, "one")](World& world) {
            static_cast<void>(world.Modify<Ui::UiNode>(one, [](Ui::UiNode& node) {
                auto element = std::make_shared<Ui::UiElement>(*node.element);
                element->rect.position.x += 5.0F;
                element->textStyle.horizontalAlign = Ui::UiHorizontalAlign::Right;
                node.element = std::move(element);
            }));
        }), "[ui-reuse-write-node]");
        CHECK(frame({}) == update);
        pair.Settle();
        // Moved: the drawing reads no parent, so before it nothing is drawn otherwise in this frame.
        const UiWorld::Hook move = [two = NodeOf(pair.ui, "two")](World& world) { static_cast<void>(world.Insert(two, K::ChildOf{kOther})); };
        CHECK_MESSAGE(frame(move) == !update, "[ui-reuse-write-move]");
        CHECK(frame({}) == update);
        pair.Settle();
        const auto glyphs = [&pair] { return All<Ui::UiGlyphDraw>(pair.ui.State().drawList).size(); };
        const std::size_t drawn = glyphs();
        CHECK_MESSAGE(!frame([only = NodeOf(pair.ui, "only")](World& world) { static_cast<void>(world.Despawn(only)); }), "[ui-reuse-write-gone]");
        CHECK_MESSAGE(glyphs() == drawn - 4, "[ui-reuse-write-gone]");
        CHECK(frame({}) == update);
        pair.Settle();
    }
}

TEST_CASE("ui_reuse: L6 a root that failed, or lost its camera or its state, is made anew once it is back") {
    Pair pair;
    pair.Settle();
    const auto keeps = [&pair](const std::string& tag, const bool shown) {
        CHECK_MESSAGE(!pair.Keeps(tag), tag);
        CHECK_MESSAGE(pair.ui.State().shown == shown, tag);
    };
    pair.InUpdate([](World& world) {
        static_cast<void>(world.Modify<Ui::UiRootState>(kRoot, [](Ui::UiRootState& state) { state.failure = {Ui::UiFailureCode::RuntimeState, "test"}; }));
    });
    keeps("[ui-reuse-failed]", false);
    pair.InUpdate({});
    keeps("[ui-reuse-failed]", true);
    pair.Both([](UiWorld& ui) { ui.World().GetMut<Camera>(kCamera)->active = false; });
    keeps("[ui-reuse-camera]", false);
    pair.Both([](UiWorld& ui) { ui.World().GetMut<Camera>(kCamera)->active = true; });
    keeps("[ui-reuse-camera]", true);
    pair.Changes("[ui-reuse-state]", [](UiWorld& ui) { ui.World().Insert(kRoot, Ui::UiRootState{}); });
}

TEST_CASE("ui_reuse: C1, C2 the appearance; the focus, whether it is shown, the button pressed by the keys") {
    Pair pair;
    pair.Changes("[ui-reuse-appearance]", [](UiWorld& ui) { ui.World().ResourceMut<Ui::UiAppearance>()->text.color.red = 0.0F; });
    pair.Changes("[ui-reuse-focus]", [](UiWorld&) {}, kRoot, kNext);
    pair.Changes("[ui-reuse-focus]", [](UiWorld&) {}, kRoot, kNext);
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-activated]", kRoot, kEnter), "[ui-reuse-activated]");
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-activated]"), "[ui-reuse-activated] for one frame");
    pair.Settle();
    pair.InUpdate([](World& world) {
        static_cast<void>(world.Modify<Ui::UiRootState>(kRoot, [](Ui::UiRootState& state) { state.focusVisible = false; }));
    });
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-focus-visible]"), "[ui-reuse-focus-visible]");
}

TEST_CASE("ui_reuse: C3 what the pointer lights, and what it leaves") {
    Pair pair(false, true, true);
    const auto mouse = [&pair](const std::string& tag, void (UiWorld::*act)(float, float), const float x) {
        pair.Both([&](UiWorld& ui) { (ui.*act)(x, 10.0F); });
        CHECK_MESSAGE(!pair.Keeps(tag), tag);
    };
    pair.Settle();
    mouse("[ui-reuse-hover]", &UiWorld::Move, 60.0F);
    mouse("[ui-reuse-press]", &UiWorld::Press, 60.0F);
    mouse("[ui-reuse-press]", &UiWorld::Release, 60.0F);
    mouse("[ui-reuse-hover-left]", &UiWorld::Move, 500.0F);
    pair.Settle();
    // Moved to the other root while hovered: lit there, where picking saw no pointer; put out once the pointer is gone.
    pair.Both([](UiWorld& ui) { ui.Move(60.0F, 10.0F); });
    pair.InUpdate([two = NodeOf(pair.ui, "two")](World& world) { static_cast<void>(world.Insert(two, K::ChildOf{kOther})); });
    CHECK_FALSE(pair.Keeps("[ui-reuse-hover-moved]", kOther));
    pair.InUpdate({});
    pair.Both([](UiWorld& ui) { ui.Leave(); });
    CHECK_MESSAGE(!pair.Keeps("[ui-reuse-hover-moved]", kOther), "[ui-reuse-hover-moved]");
}

TEST_CASE("ui_reuse: C4 an edit, and its end, with input in the layout's stage too") {
    for (const bool oneStage : {false, true}) {
        CAPTURE(oneStage);
        Pair pair(oneStage);
        pair.Settle();
        CHECK_FALSE(pair.Keeps("[ui-reuse-edit]", kRoot, kNext));
        // UpdateUi puts the edit on by Commands, applied at its stage's end: drawn in this frame by a later stage, in the
        // next by the same one.
        CHECK_MESSAGE(pair.Keeps("[ui-reuse-edit]", kRoot, kEnter) == oneStage, "[ui-reuse-edit]");
        CHECK(pair.ui.Editing() == "field");
        CHECK(pair.ui.State().editArea.has_value() != oneStage);
        CHECK_MESSAGE(!pair.Keeps("[ui-reuse-edit]"), "[ui-reuse-edit]");
        CHECK_MESSAGE(pair.ui.State().editArea.has_value(), "[ui-reuse-edit]");
        for (const Ui::UiTextInput& typed : {Ui::UiTextInput{Kind::Insert, "cd"}, Ui::UiTextInput{Kind::Composition, "ef"},
                                             Ui::UiTextInput{Kind::Composition, ""}, Ui::UiTextInput{Kind::MoveLeft, ""}}) {
            CHECK_MESSAGE(!pair.Keeps("[ui-reuse-edit]", kRoot, {{typed}}), "[ui-reuse-edit]");
        }
        // The focus goes on and the edit ends; in one stage its caret is drawn once more.
        CHECK_FALSE(pair.Keeps("[ui-reuse-edit-ended]", kRoot, kNext));
        pair.Settle();
        CHECK_MESSAGE(!pair.ui.State().editArea.has_value(), "[ui-reuse-edit-ended]");
    }
}

TEST_CASE("ui_reuse: elements kept over many frames are shown and hit; one root's change leaves the other's picture") {
    Pair pair(false, true, true);
    pair.Settle();
    for (int i = 0; i < 5; ++i) CHECK(pair.Keeps("[ui-reuse-kept]"));
    CHECK_MESSAGE(pair.ui.World().Get<Ui::UiComputedNode>(NodeOf(pair.ui, "two"))->shown, "[ui-reuse-kept]");
    CHECK_MESSAGE(!pair.ui.State().drawList.commands.empty(), "[ui-reuse-kept]");
    pair.values["hp"] = std::string("42");
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-apart]", kOther), "[ui-reuse-apart]");
    pair.Both([](UiWorld& ui) { ui.World().Insert(kOther, Bindings("8")); });
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-apart]"), "[ui-reuse-apart]");
    pair.Both([](UiWorld& ui) { ui.Move(60.0F, 10.0F); });
    static_cast<void>(pair.Keeps("[ui-reuse-kept]"));
    CHECK_MESSAGE(pair.ui.Hovered() == std::vector<std::string>{"two"}, "[ui-reuse-kept]");
}

TEST_CASE("ui_reuse: a root that takes no input does nothing with it; an edit under way goes on until its binding changes") {
    Pair pair;
    const auto accepts = [](const bool on) {
        return [on](UiWorld& ui) { ui.World().GetMut<Ui::UiRoot>(kRoot)->acceptsInput = on; };
    };
    static_cast<void>(pair.Keeps("[ui-reuse-no-input]", kRoot, kEnter));
    REQUIRE(pair.ui.State().activated.has_value());
    pair.Both(accepts(false));
    CHECK_FALSE(pair.Keeps("[ui-reuse-no-input]", kRoot, kNext));
    CHECK_MESSAGE((!pair.ui.State().activated && pair.ui.Focused() == "one"), "[ui-reuse-no-input]");
    // Laid out as while it took input.
    pair.Both(accepts(true));
    pair.Settle();
    pair.Both(accepts(false));
    CHECK_MESSAGE(pair.Keeps("[ui-reuse-no-input]"), "[ui-reuse-no-input]");
    const auto actions = pair.ui.Update(kEnter, pair.values);
    CHECK_MESSAGE((actions && actions.value().empty()), "[ui-reuse-no-input]");

    pair.Both(accepts(true));
    for (const Ui::UiInput& keys : {kNext, kEnter}) static_cast<void>(pair.Keeps("[ui-reuse-no-input-edit]", kRoot, keys));
    pair.Both(accepts(false));
    for (int i = 0; i < 3; ++i) CHECK_FALSE(pair.Keeps("[ui-reuse-no-input-edit]"));
    CHECK_MESSAGE(pair.ui.Editing() == "field", "[ui-reuse-no-input-edit]");
    pair.values["name"] = std::string("other");
    CHECK_FALSE(pair.Keeps("[ui-reuse-no-input-edit]"));
    CHECK_MESSAGE(pair.ui.Editing().empty(), "[ui-reuse-no-input-edit]");
}
