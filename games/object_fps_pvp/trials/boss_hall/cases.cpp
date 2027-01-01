
// ---- The look trial of the hall of monitors (v8-product-pvp-boss-hall-trial): the running game in the trial's arena, drawn
// without a window.
namespace {
namespace M = GYO::Engine::Math;
namespace CAM = GYO::Engine::Camera;

std::string From(const char* name) {
    const char* value = std::getenv(name);
    REQUIRE_MESSAGE(value != nullptr, name);
    return value;
}
void SaveShot(const std::string& name) {
    std::ofstream out(From("SHOT_OUT") + "/" + name + ".ppm", std::ios::binary);
    out << "P6\n" << shotImage.size.width << " " << shotImage.size.height << "\n255\n";
    for (std::size_t i = 0; i + 3 < shotImage.pixels.size(); i += 4) out.write(reinterpret_cast<const char*>(&shotImage.pixels[i]), 3);
    CHECK_MESSAGE(shotTally.skippedDraws == 0U, name);
}
// The eye taken from the player; places are the hall's own, its middle the origin.
void Look(K::World& w, M::Vec3 eye, M::Vec3 towards) {
    const M::Vec3 d = towards - eye;
    T::Transform t;
    t.translation = eye + BossHall::kMiddle;
    t.rotation = M::Multiply(M::MakeQuaternionFromAxisAngle({0, 1, 0}, std::atan2(d.x, d.z)),
                             M::MakeQuaternionFromAxisAngle({1, 0, 0}, -std::atan2(d.y, std::hypot(d.x, d.z))));
    if (w.Get<PC::EyeCamera>(PC::kCamera) != nullptr) w.Remove<PC::EyeCamera>(PC::kCamera);
    w.Insert(PC::kCamera, t);
}
struct Trial final {
    std::unique_ptr<Setup> setup;
    BossHall::Hall hall;
    bool collapses;
    int sendBack = 0;  // the frames until the player is put back: in the program another World does it, later

    // seen: pictures are taken, from wherever the eye is put.
    Trial(const BossHall::Size& size, const bool seen, const bool down) : collapses(down) {
        setupContentRoot = From("SHOT_CONTENT");
        shotOn = seen;
        shotRepeat = 1;
        shotWorld = nullptr;
        std::string error;
        auto loaded = PW::LoadGameContent(*setupContentRoot, error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        auto content = std::make_shared<const PW::GameContent>(std::move(*loaded));
        const auto arena = content->FindArena(size.arena);
        REQUIRE(arena.has_value());
        setup = std::make_unique<Setup>(1, 4, *arena, std::nullopt, std::string{}, std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content));
        setup->Shown();
        if (seen) Look(setup->Client(), {BossHall::kStartX, 1.6F, -size.radius - BossHall::kStartZ}, {0, 1.6F, -size.radius - BossHall::kStartZ});
        for (int i = 0; i < 600 && !hall.Ready(); ++i) Step(0.0F);
        REQUIRE(hall.Ready());
        for (int i = 0; i < 20; ++i) Step(0.05F);
    }
    ~Trial() {
        shotOn = false;
        setupContentRoot.reset();
    }
    Trial(const Trial&) = delete;
    Trial& operator=(const Trial&) = delete;

    void Step(const float seconds, const bool again = false) {
        hall.Frame(setup->Client(), seconds, again, collapses);
        const bool back = sendBack > 0 && --sendBack == 0;
        if (hall.TakeBack()) sendBack = 3;
        // The game of two ends: the Match decides, this Client foretells.
        for (K::World* w : {&GameWorld(*setup->match), &setup->Sim()}) {
            BossHall::HoldShut(*w, hall.Shut());
            if (back) BossHall::SendBack(*w, PW::OwnPlayer(setup->Sim()));
        }
        for (const K::EntityId camera : {PC::kViewCamera, PC::kHudCamera}) setup->Client().GetMut<CAM::Camera>(camera)->active = false;
        setup->Frame();
    }
    // From one place of the play to another, a step at a time (drawn only at the end).
    void Pass(float seconds) {
        shotOn = false;
        for (; seconds > 0.05F; seconds -= 0.05F) Step(0.05F);
        shotOn = true;
        Step(seconds);
        Step(0.0F);
    }
};
constexpr M::Vec3 kNear{-4.0F, 1.6F, -9.5F}, kFar{13.0F, 1.6F, -12.5F};
// Every test is of each size.
#define BOSS_HALL_EACH_SIZE(size) \
    BossHall::Size size = BossHall::kSizes[0]; \
    SUBCASE("45") { size = BossHall::kSizes[0]; } \
    SUBCASE("56") { size = BossHall::kSizes[1]; }
} // namespace

TEST_CASE("boss hall: pictures") {
    BOSS_HALL_EACH_SIZE(size)
    Trial t(size, true, false);
    K::World& w = t.setup->Client();
    const auto shot = [&](const std::string& name, const M::Vec3 eye, const M::Vec3 towards) {
        Look(w, eye, towards);
        t.Step(0.0F);
        t.Step(0.0F);
        SaveShot(size.arena + ("-" + name));
    };
    shot("01-way-in", {BossHall::kFarEnd - 0.3F, 1.6F, -size.radius - BossHall::kStartZ}, {0, 1.5F, -size.radius - BossHall::kStartZ});
    shot("01-at-the-corner", {0, 1.6F, -size.radius - BossHall::kStartZ}, {0, 3.4F, 0});
    const M::Vec3 entered{1.0F, 1.6F, 6.0F - size.radius};
    for (int i = 0; i < 3; ++i) {
        Look(w, entered, {0, 3.4F, 0});
        t.Pass(i == 0 ? 0.6F : 0.7F);
        SaveShot(size.arena + ("-02-scan-" + std::to_string(i)));
    }
    Look(w, entered, {0, 1.8F, -size.radius});
    for (int i = 0; i < 4; ++i) {
        t.Pass(i == 0 ? 0.9F : 0.4F);
        SaveShot(size.arena + ("-02-shut-" + std::to_string(i)));
    }
    Look(w, entered, {0, 3.4F, 0});
    t.Pass(1.4F);
    SaveShot(size.arena + std::string("-02-the-lamp"));
    t.Pass(3.0F);
    shot("03-asleep", kFar, {0, 4.0F, 0});
    shot("04-wall", {size.radius - 8.0F, 1.6F, 7.0F}, {size.radius, 3.0F, 10.0F});
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(1.6F);
    REQUIRE(t.hall.Now() == BossHall::State::Round);
    SaveShot(size.arena + std::string("-05-round-a"));
    shot("05-round-a-far", kFar, {0, 4.6F, 0});
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(1.9F);
    SaveShot(size.arena + std::string("-06-round-b"));
    shot("06-round-b-far", kFar, {0, 4.6F, 0});
    t.Pass(1.8F);
    REQUIRE(t.hall.Now() == BossHall::State::Held);
    shot("07-all-eyes", kFar, {0, 4.6F, 0});
    shot("07-all-eyes-wall", {size.radius - 8.0F, 1.6F, 7.0F}, {size.radius, 3.0F, 10.0F});
    for (int i = 0; i < 5; ++i) {
        t.Pass(0.86F);
        shot("08-waking-" + std::to_string(i), kFar, {0, 4.6F, 0});
    }
    t.Pass(1.5F);
    REQUIRE(t.hall.Now() == BossHall::State::Awake);
    shot("09-awake", kFar, {0, 4.6F, 0});
    shot("09-awake-front", {0.0F, 1.6F, -11.0F}, {0, 4.4F, 0});
}

// A player who walks it, by the keys alone.
struct Walker final {
    const BossHall::Size size;
    Trial t;
    const K::EntityId own = PW::OwnPlayer(t.setup->Sim());

    Walker(const BossHall::Size& in, const bool collapses) : size(in), t(in, false, collapses) {}
    [[nodiscard]] M::Vec3 Feet() { return t.setup->Client().Get<PW::PlayerBody>(own)->feet - BossHall::kMiddle; }
    [[nodiscard]] float AlongTheWay() { return BossHall::AlongTheWay(Feet().x, Feet().z, size.radius); }
    void Press(const I::KeyCode key) { t.setup->Next().keys.push_back(Key(key)); }
    void Release(const I::KeyCode key) { t.setup->Next().keys.push_back(Key(key, I::ButtonState::Released)); }
    void Wait(const float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0F); ++i) t.Step(1.0F / 60.0F);
    }
    void Tell(const std::string& what) {
        const M::Vec3 at = Feet();
        MESSAGE("WALK " << what << ": at " << at.x << " " << at.y << " " << at.z << ", " << t.hall.Name() << ", front " << t.hall.Front() << ", hits " << t.hall.Hits());
    }
    // step: how long a frame is for the hall; the player's is a 60th.
    template <typename There>
    void Walk(const std::string& what, const I::KeyCode key, const There& there, const float step = 1.0F / 60.0F) {
        Press(key);
        int frames = 0;
        for (; frames < 3000 && !there(Feet()); ++frames) t.Step(step);
        Release(key);
        t.Step(0.0F);
        Tell(what + ", " + std::to_string(frames) + " frames");
        REQUIRE_MESSAGE(there(Feet()), what);
    }
};

// The way in comes down: who stands still or creeps is under it, who runs is not; then it is shut, and only then the red eyes.
TEST_CASE("boss hall: run") {
    BOSS_HALL_EACH_SIZE(size)
    Walker p(size, true);
    BossHall::Hall& hall = p.t.hall;
    const auto past = [](const float along) { return [along](const M::Vec3 at) { return at.x < BossHall::kStartX - along; }; };
    p.Walk("to where it begins", I::KeyCode::W, past(BossHall::kNumbers.trigger));
    p.t.Step(0.01F);
    CHECK(hall.Alarm() > 0.0F);
    p.Wait(BossHall::kNumbers.warns - 0.2F);
    CHECK(hall.Hits() == 0);
    p.Wait(3.0F);
    p.Tell("stood still");
    CHECK(hall.Hits() == 1);
    CHECK(hall.Alarm() == 0.0F);
    CHECK(p.Feet().x > BossHall::kStartX - 1.0F);
    p.Press(I::KeyCode::ControlLeft);
    p.Press(I::KeyCode::W);
    float reached = 0;
    for (int i = 0; i < 1800 && hall.Hits() == 1; ++i) {
        reached = p.AlongTheWay();
        p.t.Step(1.0F / 60.0F);
    }
    p.Release(I::KeyCode::ControlLeft);
    p.Release(I::KeyCode::W);
    p.Wait(2.0F);
    p.Tell("crept as far as " + std::to_string(reached) + " of " + std::to_string(BossHall::kWay));
    CHECK(hall.Hits() == 2);
    CHECK(reached > BossHall::kNumbers.trigger);
    CHECK(p.Feet().x > BossHall::kStartX - 1.0F);
    // Running, after a second and a half of looking back.
    p.Walk("again to where it begins", I::KeyCode::W, past(BossHall::kNumbers.trigger));
    p.Wait(1.5F);
    p.Walk("to the corner", I::KeyCode::W, past(BossHall::kStartX - 0.5F));
    p.Walk("in", I::KeyCode::D, [&](const M::Vec3 at) { return at.z > 4.5F - size.radius; });
    CHECK(hall.Hits() == 2);
    CHECK_FALSE(hall.Shut());
    float seconds = 0;
    for (; seconds < 12.0F && !hall.Shut(); seconds += 1.0F / 60.0F) p.t.Step(1.0F / 60.0F);
    p.Tell("shut after " + std::to_string(seconds) + " s");
    CHECK(hall.Shut());
    CHECK(hall.Hits() == 2);
    p.Wait(BossHall::kNumbers.hush - 0.2F);
    CHECK(hall.Doing() == "0 ASLEEP");
    p.Wait(0.5F);
    CHECK(hall.Doing() == "0 SCAN");
    p.Press(I::KeyCode::A);
    p.Wait(3.0F);
    p.Release(I::KeyCode::A);
    p.t.Step(0.0F);
    p.Tell("back");
    CHECK(p.Feet().z > 0.7F - size.radius);
    p.Walk("from the gate", I::KeyCode::D, [&](const M::Vec3 at) { return at.z > 3.5F - size.radius; });
    p.Walk("aside", I::KeyCode::W, [](const M::Vec3 at) { return at.x < -3.3F; });
    p.Wait(4.0F);
    p.Walk("near", I::KeyCode::D, [&](const M::Vec3 at) { return at.z > 1.0F - size.wakesAt; });
    CHECK(hall.Now() == BossHall::State::Round);
    p.Wait(12.0F);
    CHECK(hall.Now() == BossHall::State::Awake);
    // The other play, and this one again, from the start.
    p.t.collapses = false;
    p.Wait(1.5F);
    p.Tell("the other play");
    CHECK_FALSE(hall.Shut());
    CHECK(p.Feet().x > BossHall::kStartX - 1.0F);
    p.Walk("to where it would begin", I::KeyCode::W, past(BossHall::kNumbers.trigger + 2.0F));
    p.Wait(4.0F);
    CHECK(hall.Hits() == 2);
}

// Of the way in coming down.
TEST_CASE("boss hall: run pictures") {
    BOSS_HALL_EACH_SIZE(size)
    Trial t(size, true, true);
    K::World& w = t.setup->Client();
    const auto on = [&](const float along) {
        BossHall::V3 heading{};
        const BossHall::V3 at = BossHall::OnTheWay(along, BossHall::kHalfWide, size.radius, heading);
        return M::Vec3{at[0], 1.6F, at[2]};
    };
    const auto shot = [&](const std::string& name, const M::Vec3 eye, const M::Vec3 towards, const float seconds) {
        Look(w, eye, towards);
        if (seconds > 0.0F) t.Pass(seconds);
        t.Step(0.0F);
        t.Step(0.0F);
        SaveShot(size.arena + ("-run-" + name));
    };
    shot("01-start", on(0.0F), on(15.0F), 0.0F);
    shot("02-before", on(9.0F), on(19.0F) + M::Vec3{0, 0.8F, 0}, 0.0F);
    shot("03-warned", on(10.5F), on(0.0F), 1.06F);
    shot("04-ahead", on(10.5F), on(19.0F), 0.1F);
    shot("05-falling", on(13.0F), on(0.0F), 0.75F);
    shot("06-falling", on(17.0F), on(5.0F), 0.9F);
    shot("07-corner", on(26.0F), on(21.0F), 2.6F);
    const M::Vec3 entered{1.0F, 1.6F, 6.0F - size.radius};
    shot("08-from-the-hall", entered, {0, 1.8F, -size.radius}, 1.4F);
    for (int i = 0; i < 3; ++i) shot("09-shut-" + std::to_string(i), entered, {0, 1.8F, -size.radius}, 0.5F);
    REQUIRE(t.hall.Hits() == 0);
    REQUIRE(t.hall.Shut());
    shot("10-hush", entered, {0, 3.4F, 0}, 0.5F);
    shot("11-scan", entered, {0, 3.4F, 0}, 2.2F);
    shot("12-the-lamp", entered, {0, 3.4F, 0}, 2.7F);
}

// In, round the stand, to the doll, and when it is awake past it to the far wall.
TEST_CASE("boss hall: walked") {
    BOSS_HALL_EACH_SIZE(size)
    Walker p(size, false);
    Trial& t = p.t;
    const auto feet = [&] { return p.Feet(); };
    const auto walk = [&](const char* what, const I::KeyCode key, const auto& there) { p.Walk(what, key, there, 1.0F / 240.0F); };
    // It begins facing -X.
    walk("to the corner", I::KeyCode::W, [](const M::Vec3 p) { return p.x < 0.5F; });
    CHECK_FALSE(t.hall.Shut());
    walk("in", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 4.5F - size.radius; });
    CHECK_FALSE(t.hall.Shut());  // the red eyes first
    for (int i = 0; i < 90; ++i) t.Step(0.05F);
    CHECK(t.hall.Shut());
    // Back again: it does not let them.
    t.setup->Next().keys.push_back(Key(I::KeyCode::A));
    for (int i = 0; i < 200; ++i) t.Step(1.0F / 60.0F);
    t.setup->Next().keys.push_back(Key(I::KeyCode::A, I::ButtonState::Released));
    t.Step(0.0F);
    MESSAGE("WALK back: at " << feet().z + size.radius << " inside");
    CHECK(feet().z > 0.7F - size.radius);
    CHECK(feet().z < 1.5F - size.radius);
    walk("from the gate", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 3.5F - size.radius; });
    walk("aside", I::KeyCode::W, [](const M::Vec3 p) { return p.x < -3.3F; });
    CHECK(t.hall.Now() == BossHall::State::Asleep);
    walk("near", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 1.0F - size.wakesAt; });
    t.Step(0.01F);
    CHECK(t.hall.Now() == BossHall::State::Round);
    for (int i = 0; i < 240; ++i) t.Step(0.05F);
    CHECK(t.hall.Now() == BossHall::State::Awake);
    walk("past it", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > size.radius - 6.0F; });
    t.Step(0.0F, true);
    CHECK(t.hall.Now() == BossHall::State::Asleep);
    CHECK_FALSE(t.hall.Shut());
    for (int i = 0; i < 30; ++i) t.Step(0.05F);
    CHECK(feet().x > BossHall::kStartX - 1.0F);
    // And once more.
    walk("to the corner again", I::KeyCode::W, [](const M::Vec3 p) { return p.x < 0.5F; });
    walk("in again", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 4.5F - size.radius; });
    // Out while the red eyes go round: it is not shut before they are in once more.
    walk("out", I::KeyCode::A, [&](const M::Vec3 p) { return p.z < -1.0F - size.radius; });
    for (int i = 0; i < 90; ++i) t.Step(0.05F);
    CHECK_FALSE(t.hall.Shut());
    walk("in at last", I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 4.5F - size.radius; });
    t.Step(0.01F);
    CHECK(t.hall.Shut());
}

// The program's whole way, without its window: the start screen, which loads the content itself, into the hall; the other
// size and back (B), each through the Worlds' end and begin; the play; from the start (V), and the red eyes once more.
TEST_CASE("boss hall: played") {
    const std::string root = From("SHOT_CONTENT");
    setupContentRoot = root;
    setupLoad = [root] {
        PC::ClientContent::Loaded loaded;
        std::string error;
        auto game = PW::LoadGameContent(root, error);
        auto presentation = PC::LoadPresentation(root, error);
        auto merchants = game ? PW::LoadMerchants(root, *game, error) : std::nullopt;
        if (!game || !presentation || !merchants) {
            loaded.error = error;
            return loaded;
        }
        loaded.game = std::make_shared<const PW::GameContent>(std::move(*game));
        loaded.presentation = std::make_shared<const PC::PresentationContent>(std::move(*presentation));
        loaded.merchants = std::make_shared<const PW::MerchantContent>(std::move(*merchants));
        return loaded;
    };
    std::shared_ptr<BossHall::Hung> hung;
    setupWorlds = [&hung](O::WorldDescription& solo, O::WorldDescription& frame, std::shared_ptr<PC::ClientContent> content, const std::string& directory) {
        hung = BossHall::Hang(solo, frame, std::move(content), PC::SavePath(directory));
    };
    struct Leave final {
        ~Leave() { setupWorlds = nullptr, setupLoad = nullptr, setupContentRoot.reset(); }
    } const leave;
    TempDirectory directory;
    const BossHall::Size* size = &BossHall::kSizes[0];
    auto request = RequestAt(directory, {BossHall::kMiddle.x + BossHall::kStartX, 0.0F, BossHall::kMiddle.z - size->radius - BossHall::kStartZ}, size->arena);
    request.yaw = -BossHall::kPi / 2;  // as start.sh asks
    std::string error;
    auto content = PW::LoadGameContent(root, error);
    REQUIRE_MESSAGE(content.has_value(), error);
    auto setup = PlaySetup(directory, request, std::make_shared<const PW::GameContent>(std::move(*content)));
    CHECK(setup->Screen().screen == PC::Screen::Splash);
    const auto feet = [&] { return setup->Solo().Get<PW::PlayerBody>(PW::OwnPlayer(setup->Solo()))->feet - BossHall::kMiddle; };
    const auto tell = [&](const std::string& what) { MESSAGE("PLAYED " << what << ": " << setup->Screen().arena << ", at " << feet().x << " " << feet().z << ", " << hung->name); };
    // In the game of that arena, answered, the hall there.
    const auto in = [&](const BossHall::Size& which, const std::string& what) {
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] {
            return setup->Screen().screen == PC::Screen::SoloGame && setup->Screen().arena == which.arena && PC::StatusOf(setup->Client()).started &&
                   PC::StatusOf(setup->Client()).captured && hung->hall != nullptr && hung->hall->Ready();
        }, 4000), what);
        setup->Frames(5);
        tell(what);
        CHECK(std::abs(feet().x - BossHall::kStartX) < 0.5F);
        CHECK(std::abs(feet().z + which.radius + BossHall::kStartZ) < 0.5F);
        CHECK_FALSE(setup->Client().Resource<W::WindowRequest>()->close);
        CHECK_MESSAGE(hung->name.find("OPEN 0 ASLEEP") != std::string::npos, "nothing has begun");
    };
    const auto tap = [&](const I::KeyCode key) {
        setup->Next().keys.push_back(Key(key));
        setup->Frame();
        setup->Frame();
        setup->Next().keys.push_back(Key(key, I::ButtonState::Released));
        setup->Frame();
    };
    const auto walk = [&](const I::KeyCode key, const auto& there, const std::string& what) {
        setup->Next().keys.push_back(Key(key));
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return there(feet()); }, 1500), what);
        setup->Next().keys.push_back(Key(key, I::ButtonState::Released));
        setup->Frame();
        tell(what);
    };
    const auto until = [&](const std::string& words, const int frames) {
        const bool seen = FramesUntil(*setup, [&] { return hung->name.find(words) != std::string::npos; }, frames);
        tell("until " + words);
        CHECK_MESSAGE(seen, words);
    };
    in(BossHall::kSizes[0], "from the start screen");
    tap(I::KeyCode::B);
    in(BossHall::kSizes[1], "the other size");
    tap(I::KeyCode::B);
    in(BossHall::kSizes[0], "and back");
    // The way in comes down in this play: who stands is put back to where they began, and the whole of it is as at first.
    walk(I::KeyCode::W, [](const M::Vec3 p) { return p.x < BossHall::kStartX - BossHall::kNumbers.trigger - 0.5F; }, "to where it begins");
    until("RUN", 30);
    REQUIRE(FramesUntil(*setup, [&] { return hung->hall->Hits() == 1; }, 400));
    setup->Frames(120);
    tell("under it");
    CHECK(std::abs(feet().x - BossHall::kStartX) < 0.5F);
    walk(I::KeyCode::W, [](const M::Vec3 p) { return p.x < 0.5F; }, "running, to the corner");
    walk(I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 4.0F - size->radius; }, "running, in");
    until("SHUT", 600);
    until("SCAN", 300);
    CHECK(hung->hall->Hits() == 1);
    // The other play, by its key.
    tap(I::KeyCode::N);
    setup->Frames(60);
    tell("the other play");
    CHECK(hung->name.find("RED EYES FIRST OPEN 0 ASLEEP") != std::string::npos);
    for (int turn = 0; turn < 2; ++turn) {
        walk(I::KeyCode::W, [](const M::Vec3 p) { return p.x < 0.5F; }, "to the corner");
        walk(I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 4.0F - size->radius; }, "in");
        until("SCAN", 60);
        until("SHUT", 300);
        setup->Frames(200);
        if (turn == 1) break;
        tap(I::KeyCode::V);
        setup->Frames(60);
        tell("from the start");
        CHECK(hung->name.find("OPEN 0 ASLEEP") != std::string::npos);
        CHECK(std::abs(feet().x - BossHall::kStartX) < 0.5F);
    }
    walk(I::KeyCode::W, [](const M::Vec3 p) { return p.x < -3.3F; }, "aside");
    setup->Frames(150);
    walk(I::KeyCode::D, [&](const M::Vec3 p) { return p.z > 1.0F - size->wakesAt; }, "near");
    until("AWAKE", 900);
    // Away from a hall that is shut and awake: the other one is as at first.
    tap(I::KeyCode::B);
    in(BossHall::kSizes[1], "the other size at last");
    CHECK(hung->name.find("OPEN 0 ASLEEP") != std::string::npos);
}

// What the picture costs, from a place that sees the most of it.
TEST_CASE("boss hall: time") {
    BOSS_HALL_EACH_SIZE(size)
    Trial t(size, true, false);
    K::World& w = t.setup->Client();
    MESSAGE("device " << ShotDevice().DeviceName() << ", driver " << ShotDevice().DriverName());
    const auto spread = [](std::vector<double> ms) {
        std::ranges::sort(ms);
        return std::to_string(ms[ms.size() / 2]) + " p95 " + std::to_string(ms[ms.size() * 95 / 100]);
    };
    const auto time = [&](const std::string& name) {
        std::vector<double> gpu, record, cpu;
        shotRepeat = 2;
        for (int i = 0; i < 200; ++i) {
            shotGpu.clear();
            shotRecord.clear();
            shotMatchMs = 0;
            const auto began = std::chrono::steady_clock::now();
            t.Step(0.0001F);
            cpu.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() - shotMs - shotMatchMs);
            gpu.push_back(shotGpu.at(0));
            record.push_back(shotRecord.at(0));
        }
        shotRepeat = 1;
        MESSAGE("TIME " << size.arena << " " << name << ": gpu p50 " << spread(gpu) << " | record p50 " << spread(record) << " | the Client's CPU p50 " << spread(cpu));
    };
    Look(w, kFar, {0, 4.6F, 0});
    t.Pass(8.0F);
    time("asleep");
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(0.1F);
    Look(w, kFar, {0, 4.6F, 0});
    t.Pass(5.2F);
    time("all eyes");
}
