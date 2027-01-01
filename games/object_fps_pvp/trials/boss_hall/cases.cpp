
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

    // seen: pictures are taken, from wherever the eye is put.
    explicit Trial(const bool seen = true) {
        setupContentRoot = From("SHOT_CONTENT");
        shotOn = seen;
        shotRepeat = 1;
        shotWorld = nullptr;
        std::string error;
        auto loaded = PW::LoadGameContent(*setupContentRoot, error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        auto content = std::make_shared<const PW::GameContent>(std::move(*loaded));
        const auto arena = content->FindArena(BossHall::kArena);
        REQUIRE(arena.has_value());
        setup = std::make_unique<Setup>(1, 4, *arena, std::nullopt, std::string{}, std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content));
        setup->Shown();
        if (seen) Look(setup->Client(), {0, 1.6F, -22}, {0, 1.6F, 0});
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
constexpr M::Vec3 kNear{-3.0F, 1.6F, -7.2F}, kFar{9.0F, 1.6F, -9.5F};
} // namespace

TEST_CASE("boss hall: pictures") {
    Trial t;
    K::World& w = t.setup->Client();
    const auto shot = [&](const std::string& name, const M::Vec3 eye, const M::Vec3 towards) {
        Look(w, eye, towards);
        t.Step(0.0F);
        t.Step(0.0F);
        SaveShot(name);
    };
    shot("01-way-in", {0, 1.6F, -22}, {0, 1.9F, 0});
    shot("02-round-the-stand", {4.2F, 1.6F, -13.2F}, {0, 2.6F, 0});
    shot("03-asleep", kFar, {0, 3.0F, 0});
    shot("04-wall", {10.0F, 1.6F, 5.0F}, {16.5F, 3.0F, 8.0F});
    Look(w, kNear, {0, 3.0F, 0});
    t.Pass(1.6F);
    REQUIRE(t.hall.Now() == BossHall::State::Round);
    SaveShot("05-round-a");
    shot("05-round-a-far", kFar, {0, 3.5F, 0});
    Look(w, kNear, {0, 3.0F, 0});
    t.Pass(1.9F);
    SaveShot("06-round-b");
    shot("06-round-b-far", kFar, {0, 3.5F, 0});
    t.Pass(1.8F);
    REQUIRE(t.hall.Now() == BossHall::State::Held);
    shot("07-all-eyes", kFar, {0, 3.5F, 0});
    shot("07-all-eyes-wall", {10.0F, 1.6F, 5.0F}, {16.5F, 3.0F, 8.0F});
    for (int i = 0; i < 5; ++i) {
        t.Pass(0.86F);
        shot("08-waking-" + std::to_string(i), kFar, {0, 3.5F, 0});
    }
    t.Pass(1.5F);
    REQUIRE(t.hall.Now() == BossHall::State::Awake);
    shot("09-awake", kFar, {0, 3.5F, 0});
    shot("09-awake-front", {0.0F, 1.6F, -8.0F}, {0, 3.4F, 0});
}

// A player who walks it, by the keys alone: in, round the stand, to the doll, and when it is awake past it to the far wall.
TEST_CASE("boss hall: walked") {
    Trial t(false);
    K::World& w = t.setup->Client();
    const K::EntityId own = PW::OwnPlayer(t.setup->Sim());
    const auto feet = [&] { return w.Get<PW::PlayerBody>(own)->feet - BossHall::kMiddle; };
    const auto walk = [&](const char* what, const I::KeyCode key, const auto& there) {
        t.setup->Next().keys.push_back(Key(key));
        int frames = 0;
        for (; frames < 3000 && !there(feet()); ++frames) t.Step(1.0F / 240.0F);
        t.setup->Next().keys.push_back(Key(key, I::ButtonState::Released));
        t.Step(0.0F);
        const M::Vec3 at = feet();
        MESSAGE("WALK " << what << ": " << frames << " frames, at " << at.x << " " << at.y << " " << at.z << ", " << t.hall.Name());
        REQUIRE_MESSAGE(there(at), what);
    };
    walk("in", I::KeyCode::W, [](const M::Vec3 p) { return p.z > -14.3F; });
    walk("aside", I::KeyCode::D, [](const M::Vec3 p) { return p.x > 3.3F; });
    CHECK(t.hall.Now() == BossHall::State::Asleep);
    walk("near", I::KeyCode::W, [](const M::Vec3 p) { return p.z > -6.5F; });
    t.Step(0.01F);
    CHECK(t.hall.Now() == BossHall::State::Round);
    for (int i = 0; i < 240; ++i) t.Step(0.05F);
    CHECK(t.hall.Now() == BossHall::State::Awake);
    walk("past it", I::KeyCode::W, [](const M::Vec3 p) { return p.z > 11.0F; });
    t.Step(0.0F, true);
    CHECK(t.hall.Now() == BossHall::State::Falling);
    for (int i = 0; i < 100; ++i) t.Step(0.05F);
    CHECK(t.hall.Now() == BossHall::State::Asleep);
}

// What the picture costs, from a place that sees the most of it.
TEST_CASE("boss hall: time") {
    Trial t;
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
        MESSAGE("TIME " << name << ": gpu p50 " << spread(gpu) << " | record p50 " << spread(record) << " | the Client's CPU p50 " << spread(cpu));
    };
    Look(w, kFar, {0, 3.5F, 0});
    time("asleep");
    Look(w, kNear, {0, 3.0F, 0});
    t.Pass(0.1F);
    Look(w, kFar, {0, 3.5F, 0});
    t.Pass(5.2F);
    time("all eyes");
}
