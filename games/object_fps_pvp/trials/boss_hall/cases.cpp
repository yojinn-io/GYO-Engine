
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
    float health = 1;
    int sendBack = 0;  // the frames until the player is put back: in the program another World does it, later

    // seen: pictures are taken, from wherever the eye is put.
    Trial(const BossHall::Size& size, const bool seen) {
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
        if (seen) Look(setup->Client(), {0, 1.6F, BossHall::OnTheRooms(BossHall::kStart, size.radius)}, {0, 1.5F, 0});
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
        hall.Frame(setup->Client(), seconds, again);
        // The health is counted here; the game's own is in "played", where the player's World is the one that decides.
        health = hall.Among() ? health - seconds / BossHall::kNumbers.drains : health;
        if (health <= 0.0F) hall.Died();
        const bool back = sendBack > 0 && --sendBack == 0;
        if (hall.TakeBack()) sendBack = 3, health = 1;
        // The game of two ends: the Match decides, this Client foretells.
        for (K::World* w : {&GameWorld(*setup->match), &setup->Sim()}) {
            BossHall::HoldShut(*w, hall.Solid());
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
constexpr M::Vec3 kNear{-3.0F, 1.6F, -7.5F};  // where every size's eyes have begun
M::Vec3 Far(const BossHall::Size& size) { return {0.578F * size.radius, 1.6F, -0.556F * size.radius}; }
// Through all the rooms, the eye put where they want it each time: in the hall, nothing begun there.
void Through(Trial& t, const BossHall::Size& size) {
    for (int i = t.hall.Passed(); i < BossHall::kRooms; ++i) {
        for (const float along : {(static_cast<float>(i) + BossHall::kNumbers.opensAt) * BossHall::kDeep + 0.2F, static_cast<float>(i + 1) * BossHall::kDeep + BossHall::kNumbers.past + 0.1F}) {
            Look(t.setup->Client(), {0, 1.6F, BossHall::OnTheRooms(along, size.radius)}, {0, 1.5F, 0});
            t.Step(0.05F);
        }
    }
    REQUIRE(t.hall.Passed() == BossHall::kRooms);
}
// Every test is of each size.
#define BOSS_HALL_EACH_SIZE(size) \
    BossHall::Size size = BossHall::kSizes[0]; \
    SUBCASE("35") { size = BossHall::kSizes[0]; } \
    SUBCASE("45") { size = BossHall::kSizes[1]; }
} // namespace

TEST_CASE("boss hall: pictures") {
    BOSS_HALL_EACH_SIZE(size)
    Trial t(size, true);
    K::World& w = t.setup->Client();
    const auto shot = [&](const std::string& name, const M::Vec3 eye, const M::Vec3 towards) {
        Look(w, eye, towards);
        t.Step(0.0F);
        t.Step(0.0F);
        SaveShot(size.arena + ("-" + name));
    };
    // The rooms: from a place along them, on or back.
    const auto room = [&](const std::string& name, const float along, const bool on, const float seconds, const float x = 0.0F) {
        const float z = BossHall::OnTheRooms(along, size.radius);
        Look(w, {x, 1.6F, z}, {0.3F * x, on ? 1.45F : 1.0F, z + (on ? 5.0F : -5.0F)});
        if (seconds > 0.0F) t.Pass(seconds);
        t.Step(0.0F);
        t.Step(0.0F);
        if (!name.empty()) SaveShot(size.arena + ("-room-" + name));
    };
    constexpr float kDeep = BossHall::kDeep;
    room("01-start", BossHall::kStart + 0.9F, true, 0.1F);
    room("02-opens", 0.5F * kDeep + 0.1F, true, 0.22F);
    room("03-open", 0.5F * kDeep + 0.1F, true, 0.5F);
    // From the middle of a room, the way on and the way back: told apart at a look.
    room("", kDeep + 1.0F, true, 0.2F);
    room("04-quiet-ahead", kDeep + 2.6F, true, 0.0F);
    room("05-quiet-back", kDeep + 2.6F, false, 0.0F);
    room("", 1.5F * kDeep + 0.2F, true, 0.5F);
    room("", 2 * kDeep + 1.0F, true, 0.2F);
    REQUIRE(t.hall.Passed() == 2);
    room("", 2.5F * kDeep + 0.2F, true, 0.5F);
    room("", 3 * kDeep + 1.0F, true, 0.1F);
    room("06-eyes-far", 3.5F * kDeep, false, 0.7F);
    room("07-the-fourth-back", 3.5F * kDeep, false, 0.5F);
    room("08-the-fourth-ahead", 3.5F * kDeep, true, 0.0F);
    room("09-eyes-near", 3.5F * kDeep, false, 1.0F);
    for (int i = 4; i < BossHall::kRooms; ++i) {
        room("", static_cast<float>(i) * kDeep + 1.0F, true, 0.2F);
        room(i == 5 ? "10-the-sixth-back" : "", (static_cast<float>(i) + 0.5F) * kDeep + 0.2F, false, 0.5F);
        if (i == 5) room("11-the-sixth-ahead", (static_cast<float>(i) + 0.5F) * kDeep + 0.2F, true, 0.0F);
    }
    room("12-the-last-ahead", BossHall::kWay - 2.5F, true, 0.0F);
    CHECK(t.hall.Deaths() == 0);
    room("13-in-the-door", BossHall::kWay + 0.7F, true, 0.0F);
    room("14-the-door-shut-ahead", BossHall::kWay + 1.1F, true, 0.5F);
    room("15-the-door-shut-back", BossHall::kWay + BossHall::kHeapDeep + 5.0F, false, 0.0F);
    REQUIRE(t.hall.Passed() == BossHall::kRooms);
    t.Pass(BossHall::kNumbers.hush);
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
    shot("03-asleep", Far(size), {0, 4.0F, 0});
    shot("04-wall", {size.radius - 8.0F, 1.6F, 7.0F}, {size.radius, 3.0F, 10.0F});
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(1.6F);
    REQUIRE(t.hall.Now() == BossHall::State::Round);
    SaveShot(size.arena + std::string("-05-round-a"));
    shot("05-round-a-far", Far(size), {0, 4.6F, 0});
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(1.9F);
    SaveShot(size.arena + std::string("-06-round-b"));
    shot("06-round-b-far", Far(size), {0, 4.6F, 0});
    t.Pass(1.8F);
    REQUIRE(t.hall.Now() == BossHall::State::Held);
    shot("07-all-eyes", Far(size), {0, 4.6F, 0});
    shot("07-all-eyes-wall", {size.radius - 8.0F, 1.6F, 7.0F}, {size.radius, 3.0F, 10.0F});
    for (int i = 0; i < 5; ++i) {
        t.Pass(0.86F);
        shot("08-waking-" + std::to_string(i), Far(size), {0, 4.6F, 0});
    }
    t.Pass(1.5F);
    REQUIRE(t.hall.Now() == BossHall::State::Awake);
    shot("09-awake", Far(size), {0, 4.6F, 0});
    shot("09-awake-from-the-door", {0.0F, 1.6F, 0.6F - size.radius}, {0, 4.0F, 0});
    shot("09-awake-front", {0.0F, 1.6F, -11.0F}, {0, 4.4F, 0});
    // Each height, from one place: by the wall, in the middle, near.
    for (const float tall : BossHall::kDollHeights) {
        t.hall.Tall(tall);
        const std::string name = "tall-" + std::to_string(static_cast<int>(tall));
        shot(name + "-a-wall", {0.0F, 1.6F, 2.4F - size.radius}, {0, 5.0F, 0});
        shot(name + "-b-middle", {0.0F, 1.6F, -0.6F * size.radius}, {0, 5.0F, 0});
        shot(name + "-c-near", {0.0F, 1.6F, -8.0F}, {0, 6.0F, 0});
        shot(name + "-d-above", {0.0F, 15.0F, 2.4F - size.radius}, {0, 6.0F, 0});
    }
}

// A player who walks it, by the keys alone.
struct Walker final {
    const BossHall::Size size;
    Trial t;
    const K::EntityId own = PW::OwnPlayer(t.setup->Sim());

    explicit Walker(const BossHall::Size& in) : size(in), t(in, false) {}
    [[nodiscard]] M::Vec3 Feet() { return t.setup->Client().Get<PW::PlayerBody>(own)->feet - BossHall::kMiddle; }
    [[nodiscard]] float Along() { return BossHall::AlongTheRooms(Feet().z, size.radius); }
    void Press(const I::KeyCode key) { t.setup->Next().keys.push_back(Key(key)); }
    void Release(const I::KeyCode key) { t.setup->Next().keys.push_back(Key(key, I::ButtonState::Released)); }
    void Wait(const float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0F); ++i) t.Step(1.0F / 60.0F);
    }
    void Tell(const std::string& what) {
        const M::Vec3 at = Feet();
        MESSAGE("WALK " << what << ": at " << at.x << " " << at.y << " " << at.z << ", along " << Along() << ", " << t.hall.Name() << ", front " << t.hall.Front() << ", health " << t.health << ", deaths " << t.hall.Deaths());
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

// The rooms: who stands still is reached and has none left in the end, who creeps too, who runs out of it keeps the rest, and no one goes back through a door. Then the hall: shut
// behind them after the red eyes, round the stand, to the doll, and when it is awake past it to the far wall.
TEST_CASE("boss hall: walked, the doors shut") {
    BOSS_HALL_EACH_SIZE(size)
    Walker p(size);
    BossHall::Hall& hall = p.t.hall;
    hall.Stay(false);
    constexpr float kDeep = BossHall::kDeep;
    const auto along = [&](const float to) { return [&size, to](const M::Vec3 at) { return BossHall::AlongTheRooms(at.z, size.radius) > to; }; };
    const auto inside = [&](const float to) { return [&size, to](const M::Vec3 at) { return at.z > to - size.radius; }; };
    const auto atStart = [&] { return std::abs(p.Along() - BossHall::kStart) < 1.0F; };
    std::array<int, 2> heard{};
    const auto listen = [&] { for (const BossHall::Heard& one : hall.TakeHeard()) ++heard[static_cast<std::size_t>(one.sound)]; };
    p.Walk("to the second room", I::KeyCode::W, along(kDeep + 1.5F));
    CHECK(hall.Passed() == 1);
    p.Press(I::KeyCode::S);
    p.Wait(2.5F);
    p.Release(I::KeyCode::S);
    p.Tell("back at the door");
    CHECK(p.Along() > kDeep + 0.25F);
    CHECK(p.Along() < kDeep + 0.6F);
    CHECK(hall.Front() < 0.0F);  // none come yet
    listen();
    CHECK(heard[0] == 1);
    CHECK(heard[1] == 1);
    p.Walk("to the third room", I::KeyCode::W, along(2 * kDeep + 1.5F));
    CHECK(hall.Passed() == 2);
    p.Wait(BossHall::kNumbers.eyesAfter + 0.3F);
    CHECK(hall.Front() > 2 * kDeep);
    CHECK(hall.Deaths() == 0);
    p.Wait(2.5F);
    p.Tell("stood among them");
    CHECK(hall.Among());
    CHECK(p.t.health < 0.85F);
    CHECK(p.t.health > 0.3F);
    // Out of them, a little hurt: it stays as it is.
    p.Walk("out of them", I::KeyCode::W, along(3 * kDeep - 0.5F));
    CHECK_FALSE(hall.Among());
    const float kept = p.t.health;
    p.Wait(0.1F);  // they are half a metre behind, and come on
    CHECK(p.t.health == kept);
    CHECK(hall.Deaths() == 0);
    p.Wait(7.5F);
    p.Tell("stood still");
    CHECK(hall.Deaths() == 1);
    CHECK(hall.Passed() == 0);
    CHECK(atStart());
    p.Press(I::KeyCode::ControlLeft);
    p.Press(I::KeyCode::W);
    float reached = 0;
    for (int i = 0; i < 2400 && hall.Deaths() == 1 && hall.Passed() < BossHall::kRooms; ++i) {
        reached = p.Along();
        p.t.Step(1.0F / 60.0F);
    }
    p.Release(I::KeyCode::ControlLeft);
    p.Release(I::KeyCode::W);
    p.Wait(2.0F);
    p.Tell("crept as far as " + std::to_string(reached) + " of " + std::to_string(BossHall::kWay));
    CHECK(hall.Deaths() == 2);
    CHECK(reached > 2 * kDeep);
    CHECK(atStart());
    for (int turn = 0; turn < 2; ++turn) {
        p.Walk("running, in", I::KeyCode::W, inside(4.5F));
        CHECK(hall.Deaths() == 2);
        CHECK(hall.Passed() == BossHall::kRooms);
        CHECK_FALSE(hall.Shut());  // the red eyes first, and before them nothing
        CHECK(hall.Front() < 0.0F);
        p.Wait(0.3F);
        CHECK(hall.Doing() == "0 ASLEEP");
        if (turn == 1) {
            // Out while they go round: it is not shut before the player is in once more.
            p.Walk("out", I::KeyCode::S, [&](const M::Vec3 at) { return at.z < -1.0F - size.radius; });
            p.Wait(5.5F);
            CHECK_FALSE(hall.Shut());
            p.Walk("in at last", I::KeyCode::W, inside(4.5F));
            p.t.Step(0.01F);
            CHECK(hall.Shut());
            break;
        }
        p.Wait(5.5F);
        CHECK(hall.Shut());
        p.Press(I::KeyCode::S);
        p.Wait(3.0F);
        p.Release(I::KeyCode::S);
        p.Tell("back at the gate");
        CHECK(p.Feet().z > 0.7F - size.radius);
        CHECK(p.Feet().z < 1.5F - size.radius);
        p.Walk("from the gate", I::KeyCode::W, inside(3.5F));
        p.Walk("aside", I::KeyCode::A, [](const M::Vec3 at) { return at.x < -3.3F; });
        p.Wait(3.0F);
        CHECK(hall.Now() == BossHall::State::Asleep);
        p.Walk("near", I::KeyCode::W, [&](const M::Vec3 at) { return at.z > 1.0F - size.wakesAt; });
        p.t.Step(0.01F);
        CHECK(hall.Now() == BossHall::State::Round);
        p.Wait(12.0F);
        CHECK(hall.Now() == BossHall::State::Awake);
        p.Walk("past it", I::KeyCode::W, [&](const M::Vec3 at) { return at.z > size.radius - 6.0F; });
        p.t.Step(0.0F, true);
        CHECK(hall.Now() == BossHall::State::Asleep);
        CHECK_FALSE(hall.Shut());
        p.Wait(1.5F);
        CHECK(atStart());
    }
}

// The same where the doors passed stay open: back is free until the red eyes come; then it is through them, and nowhere behind them
// is safe. Who runs on is not reached, and the last door shuts as ever.
TEST_CASE("boss hall: walked, the doors open") {
    BOSS_HALL_EACH_SIZE(size)
    Walker p(size);
    BossHall::Hall& hall = p.t.hall;
    constexpr float kDeep = BossHall::kDeep;
    const auto along = [&](const float to) { return [&size, to](const M::Vec3 at) { return BossHall::AlongTheRooms(at.z, size.radius) > to; }; };
    const auto back = [&](const float to) { return [&size, to](const M::Vec3 at) { return BossHall::AlongTheRooms(at.z, size.radius) < to; }; };
    const auto inside = [&](const float to) { return [&size, to](const M::Vec3 at) { return at.z > to - size.radius; }; };
    p.Walk("to the second room", I::KeyCode::W, along(kDeep + 1.5F));
    p.Walk("back to the first", I::KeyCode::S, back(1.0F));
    CHECK(hall.Front() < 0.0F);
    CHECK(hall.Deaths() == 0);
    p.Walk("to the fourth room", I::KeyCode::W, along(3 * kDeep + 1.5F));
    CHECK(hall.Passed() == 3);
    // They have only just begun, from the first room's back wall, not from behind the player.
    CHECK(hall.Front() > 0.0F);
    CHECK(hall.Front() < kDeep);
    CHECK_FALSE(hall.Among());
    CHECK(p.t.health == 1.0F);
    for (int i = 0; i < 600 && !hall.Among(); ++i) p.t.Step(1.0F / 60.0F);
    p.Tell("reached");
    CHECK(hall.Among());
    // Back to the first room through all of them: among them all the way, and none left in the end.
    p.Press(I::KeyCode::S);
    bool safe = false;
    float least = 99;
    for (int i = 0; i < 600 && hall.Deaths() == 0; ++i) {
        p.t.Step(1.0F / 60.0F);
        if (hall.Deaths() == 0) safe = safe || !hall.Among(), least = std::min(least, p.Along());
    }
    p.Release(I::KeyCode::S);
    p.Tell("ran back as far as " + std::to_string(least));
    CHECK_FALSE(safe);
    CHECK(least < 1.5F);
    CHECK(hall.Deaths() == 1);
    p.Wait(2.5F);
    CHECK(std::abs(p.Along() - BossHall::kStart) < 1.0F);
    float gap = 99;
    p.Walk("running, in", I::KeyCode::W, [&](const M::Vec3 at) {
        if (hall.Front() > 2 * kDeep) gap = std::min(gap, BossHall::AlongTheRooms(at.z, size.radius) - hall.Front());
        return inside(4.5F)(at);
    });
    MESSAGE("WALK the nearest they came to who ran: " << gap);
    CHECK(gap > 4.0F);
    CHECK(gap < 8.0F);
    CHECK(hall.Deaths() == 1);
    CHECK(p.t.health == 1.0F);
    CHECK(hall.Passed() == BossHall::kRooms);
    CHECK(hall.Solid() == BossHall::kRooms - 1);
    p.Wait(5.5F);
    CHECK(hall.Shut());
}

// What a picture cannot tell: how high the doll is, as it lies and as it is awake. Every triangle of it is written for more.
TEST_CASE("boss hall: tall") {
    namespace A = BossHall::A;
    namespace MD = BossHall::MD;
    const BossHall::Size& size = BossHall::kSizes[0];
    Trial t(size, true);
    K::World& w = t.setup->Client();
    const auto measure = [&](const std::string& name, const bool write) {
        constexpr K::EntityId kFirst = 3'910'101;
        const auto* view = w.Resource<WA::AssetView>();
        std::ofstream out;
        if (write) out.open(From("SHOT_OUT") + "/doll-" + name + ".txt");
        float low = 99, high = -99, left = 99, right = -99, nearest = 99, farthest = -99;
        std::string highest;
        for (K::EntityId id = kFirst; w.Get<R::Mesh3d>(id) != nullptr && w.Get<R::SkinPose>(id) != nullptr; ++id) {
            const auto& mesh = *w.Get<R::Mesh3d>(id);
            const MD::ModelData* model = view->Get(std::get<A::Handle<MD::ModelData>>(mesh.model));
            REQUIRE(model != nullptr);
            const MD::Mesh& part = model->meshes[mesh.mesh];
            if (part.skin == MD::kNoSkin) continue;
            const auto& nodes = w.Get<R::SkinPose>(id)->nodes;
            const M::Matrix4& global = w.Get<T::GlobalTransform>(id)->matrix;
            std::vector<M::Vec3> at;
            for (const R::Vertex3D& v : R::SkinVertices(*model, part, nodes)) at.push_back(M::TransformPoint(global, v.position) - BossHall::kMiddle);
            for (const M::Vec3& p : at) {
                if (p.y > high) high = p.y, highest = part.name;
                low = std::min(low, p.y), left = std::min(left, p.x), right = std::max(right, p.x), nearest = std::min(nearest, p.z), farthest = std::max(farthest, p.z);
            }
            if (!write) continue;
            for (const std::uint32_t i : part.indices) out << "v " << mesh.mesh << " " << at[i].x << " " << at[i].y << " " << at[i].z << " " << part.uvs[i].x << " " << part.uvs[i].y << "\n";
            if (id == kFirst) {
                for (std::size_t n = 0; n < nodes.size(); ++n) {
                    const M::Vec3 p = M::TransformPoint(global, M::TransformPoint(nodes[n], M::Vec3{})) - BossHall::kMiddle;
                    out << "n " << p.x << " " << p.y << " " << p.z << " " << model->nodes[n].name << "\n";
                }
            }
        }
        MESSAGE("TALL " << name << ": " << low << " to " << high << " (" << highest << "), x " << left << " to " << right << ", z " << nearest << " to " << farthest);
    };
    shotOn = false;
    measure("asleep", true);
    Through(t, size);
    Look(w, {0, 1.6F, 6.0F - size.radius}, {0, 3, 0});
    for (int i = 0; i < 1200 && !t.hall.Shut(); ++i) t.Step(0.05F);
    Look(w, kNear, {0, 4, 0});
    for (int i = 0; i < 1200 && t.hall.Now() != BossHall::State::Waking; ++i) t.Step(0.05F);
    for (int i = 0; i < 1200 && t.hall.Now() == BossHall::State::Waking; ++i) t.Step(0.01F);
    REQUIRE(t.hall.Now() == BossHall::State::Awake);
    measure("before-it-falls", true);
    for (int i = 0; i < 40; ++i) t.Step(0.05F);
    for (int i = 0; i < 60; ++i) {
        measure("awake-" + std::to_string(i), i % 15 == 0);
        t.Step(0.1F);
    }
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
        ~Leave() { shotOn = false, setupWorlds = nullptr, setupLoad = nullptr, setupContentRoot.reset(); }
    } const leave;
    // Every frame is drawn: what a World loads is given to the device once, in the frame it is loaded.
    shotOn = true;
    shotRepeat = 1;
    shotWorld = nullptr;
    TempDirectory directory;
    const BossHall::Size* size = &BossHall::kSizes[0];
    auto request = RequestAt(directory, BossHall::kMiddle + M::Vec3{0.0F, 0.0F, BossHall::OnTheRooms(BossHall::kStart, size->radius)}, size->arena);
    request.yaw = 0.0F;  // as start.sh asks
    std::string error;
    auto content = PW::LoadGameContent(root, error);
    REQUIRE_MESSAGE(content.has_value(), error);
    auto setup = PlaySetup(directory, request, std::make_shared<const PW::GameContent>(std::move(*content)));
    CHECK(setup->Screen().screen == PC::Screen::Splash);
    const auto feet = [&] { return setup->Solo().Get<PW::PlayerBody>(PW::OwnPlayer(setup->Solo()))->feet - BossHall::kMiddle; };
    const auto tell = [&](const std::string& what) { MESSAGE("PLAYED " << what << ": " << setup->Screen().arena << ", at " << feet().x << " " << feet().z << ", " << hung->name); };
    const auto word = [&](const std::string& id) { return WordOf(setup->Client(), BossHall::kWords, id); };
    // The picture as the player has it, the words in its corner too.
    const auto shot = [&](const std::string& name) {
        setup->Frames(3);
        SaveShot(size->arena + ("-played-" + name));
    };
    // In the game of that arena, answered, the hall there.
    const auto in = [&](const BossHall::Size& which, const std::string& what) {
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] {
            return setup->Screen().screen == PC::Screen::SoloGame && setup->Screen().arena == which.arena && PC::StatusOf(setup->Client()).started &&
                   PC::StatusOf(setup->Client()).captured && hung->hall != nullptr && hung->hall->Ready();
        }, 4000), what);
        setup->Frames(5);
        tell(what);
        CHECK(std::abs(feet().x) < 0.5F);
        CHECK(std::abs(BossHall::AlongTheRooms(feet().z, which.radius) - BossHall::kStart) < 0.5F);
        CHECK_FALSE(setup->Client().Resource<W::WindowRequest>()->close);
        CHECK_MESSAGE(hung->name.find("OPEN 0 ROOM 1") != std::string::npos, "nothing has begun");
        CHECK(word("hall") == (which.radius == 17.5F ? "大廳：直徑 35 公尺（B 換）" : "大廳：直徑 45 公尺（B 換）"));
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
    // The doors shut behind (N), from the start; once more at the end they stay open.
    CHECK(hung->stay);
    tap(I::KeyCode::N);
    setup->Frames(60);
    tell("the doors shut");
    CHECK(hung->name.find("OPEN 0 ROOM 1, DOORS SHUT") != std::string::npos);
    CHECK(word("doors") == "身後的門：關（N 換）");
    shot("the-start");
    for (const auto& [tall, words] : {std::pair{"DOLL 10 m", "Boss：10 公尺，頭頂 8.3 公尺（H 換）"}, {"DOLL 12 m", "Boss：12 公尺，頭頂 10.0 公尺（H 換）"},
                                      {"DOLL 8 m", "Boss：8 公尺，頭頂 6.7 公尺（H 換）"}}) {
        CHECK(hung->name.find(tall) == std::string::npos);
        tap(I::KeyCode::H);
        CHECK(hung->name.find(tall) != std::string::npos);
        CHECK(word("doll") == words);
    }
    tap(I::KeyCode::J);
    CHECK(word("hall").empty());
    CHECK(word("keys").empty());
    tap(I::KeyCode::J);
    CHECK_FALSE(word("keys").empty());
    tell("each height, and the first again");
    const auto atStart = [&] { return std::abs(BossHall::AlongTheRooms(feet().z, size->radius) - BossHall::kStart) < 0.5F; };
    // Who stands in the third room loses health, and in the end is put back to where they began, all of it as at first.
    // (A door that shuts is sent to the game's own player of sounds within the next frames.)
    const auto sent = [&] { return std::as_const(setup->client->Buffer()).Find<GYO::Engine::Audio::Mixer>()->Stats().submitted; };
    int shut = hung->heard[1], since = -1, played = 0;
    auto before = sent();
    const auto toTheThird = [&](const M::Vec3 at) {
        if (hung->heard[1] != shut) shut = hung->heard[1], since = 0;
        if (since < 0) before = sent();
        if (since >= 0 && ++since == 3) played += sent() > before ? 1 : 0, since = -1;
        return BossHall::AlongTheRooms(at.z, size->radius) > 2 * BossHall::kDeep + 1.5F;
    };
    walk(I::KeyCode::W, toTheThird, "to the third room");
    MESSAGE("PLAYED doors that shut and were sent to the mixer: " << played);
    CHECK(played == 2);
    until("EYES", 200);
    const auto hp = [&] { return setup->Solo().Get<PW::PlayerCombat>(PW::OwnPlayer(setup->Solo()))->hp; };
    const auto struck = [&] { return setup->Solo().Get<PW::HitLog>(PW::OwnPlayer(setup->Solo()))->hits.size(); };
    const auto full = hp();
    until("HURT", 200);
    setup->Frames(80);
    MESSAGE("PLAYED among them: " << hp() << " of " << full << ", " << struck() << " hits; the HUD " << HudWord(*setup, "health_points"));
    CHECK(hp() < full);
    CHECK(struck() > 1);
    CHECK(HudWord(*setup, "health_points") == std::to_string(hp() / 1000));
    int frames = 0;
    for (; frames < 900 && hung->hall->Deaths() == 0; ++frames) setup->Frame();
    MESSAGE("PLAYED none left after " << frames + 80 << " frames more");
    REQUIRE(hung->hall->Deaths() == 1);
    CHECK(setup->Solo().Get<PW::PlayerCombat>(PW::OwnPlayer(setup->Solo()))->life == sim::LifeState::Alive);
    setup->Frames(120);
    tell("reached");
    CHECK(hp() == full);
    CHECK(hung->name.find("OPEN 0 ROOM 1") != std::string::npos);
    CHECK(atStart());
    for (int turn = 0; turn < 2; ++turn) {
        walk(I::KeyCode::W, [&](const M::Vec3 at) { return at.z > 4.0F - size->radius; }, "running, in");
        CHECK(hung->hall->Deaths() == 1);
        until("SCAN", 200);
        until("SHUT", 300);
        setup->Frames(200);
        if (turn == 1) break;
        tap(I::KeyCode::V);
        setup->Frames(60);
        tell("from the start");
        CHECK(hung->name.find("OPEN 0 ROOM 1") != std::string::npos);
        CHECK(atStart());
    }
    MESSAGE("PLAYED heard: " << hung->heard[0] << " slide, " << hung->heard[1] << " slam");
    CHECK(hung->heard[0] >= 2 * BossHall::kRooms);
    CHECK(hung->heard[1] >= 2 * BossHall::kRooms);
    tap(I::KeyCode::N);
    setup->Frames(60);
    tell("the doors open");
    CHECK(atStart());
    const int slammed = hung->heard[1];
    walk(I::KeyCode::W, [&](const M::Vec3 at) { return at.z > 4.0F - size->radius; }, "running, in, the doors open");
    CHECK(hung->name.find("DOORS SHUT") == std::string::npos);
    CHECK(hung->hall->Deaths() == 1);
    CHECK(hung->heard[1] == slammed + 1);  // the last one
    until("SHUT", 500);
    setup->Frames(200);
    walk(I::KeyCode::A, [](const M::Vec3 at) { return at.x < -3.3F; }, "aside");
    setup->Frames(150);
    walk(I::KeyCode::W, [&](const M::Vec3 at) { return at.z > 1.0F - size->wakesAt; }, "near");
    until("AWAKE", 900);
    CHECK(word("doors") == "身後的門：不關（N 換）");
    const float far = std::hypot(feet().x, feet().z);
    MESSAGE("PLAYED the words: " << word("hall") << " / " << word("doll") << " / " << word("doors") << " / " << word("far") << " / " << word("keys") << "; the feet " << far);
    CHECK(std::abs(std::stof(word("far").substr(word("far").find("：") + std::string("：").size())) - far) < 0.3F);
    setup->Frames(60);
    shot("awake");
    // Away from a hall that is shut and awake: the other one is as at first.
    tap(I::KeyCode::B);
    in(BossHall::kSizes[1], "the other size at last");
}

// What the picture costs, from a place that sees the most of it.
TEST_CASE("boss hall: time") {
    BOSS_HALL_EACH_SIZE(size)
    Trial t(size, true);
    K::World& w = t.setup->Client();
    Through(t, size);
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
    Look(w, Far(size), {0, 4.6F, 0});
    t.Pass(8.0F);
    time("asleep");
    Look(w, kNear, {0, 4.0F, 0});
    t.Pass(0.1F);
    Look(w, Far(size), {0, 4.6F, 0});
    t.Pass(5.2F);
    time("all eyes");
}
