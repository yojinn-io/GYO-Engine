// The changing sky on a GPU (v8-product-pvp-black-hole-sky declaration, H7; label gpu, ctest object_fps_pvp.sky_shader):
// shaders/black_hole_sky.hlsl, processed as the game's content is, against the light skies-src/black_hole_sky.py
// computed with the same formulas (<sky>_<n>.hdr, what the scene is lit by). Without it a backend that draws the
// game's own shader wrong is first seen by a player. And the eyes in its hole (v8-product-pvp-black-hole-eyes), which
// the shader reads from the pictures skies-src/black_hole_eyes.py made.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Skies.hpp"
#include "object_fps_pvp/present/SkyCourse.hpp"

#include "GPUDevice.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/image/HdrDecode.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/MaterialLoader.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderLoader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace A = GYO::Engine::Asset;
namespace G = GYO::Plugins::SDLGPU;
namespace I = GYO::Engine::Image;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace present = object_fps_pvp::present;

namespace {

constexpr float kPi = 3.14159265F;
constexpr float kDegree = kPi / 180.0F;
// Each point is a texel of the computed light, the mean of 8 x 8 directions: drawn as a square of 8 x 8 pixels.
constexpr std::uint32_t kSide = 8;
constexpr std::uint32_t kColumns = 20;
// One pass costs far more than its pixels: what is wide is drawn as one square of more of them, not as many squares.
// How bright a square is drawn, of the most the picture holds: its brightest directions still fit (the thin ring across a
// dark texel is 6 times as bright as the texel).
constexpr float kDrawnAt = 0.125F;
// The picture's eight bits end near light 6, so by the sun it is only as bright as white: what is above this is not
// compared. The rest there differs by up to 0.24 and elsewhere by 0.032, of the texel's light (computed on the CPU).
constexpr float kBright = 4.0F;
constexpr float kNearSun = 0.3F;
constexpr float kElsewhere = 0.05F;
// No darker than this counts as a texel's light: the disc is black.
constexpr float kDark = 0.02F;

std::vector<std::byte> Bytes(const std::string& path) {
    auto bytes = A::ReadWholeFile(path, std::size_t{64} * 1024U * 1024U);
    REQUIRE_MESSAGE(static_cast<bool>(bytes), path);
    return std::move(*bytes);
}

template <class Loader>
typename Loader::Output Loaded(const Loader& loader, const typename Loader::Settings& settings, const std::string& path) {
    const std::vector<std::byte> bytes = Bytes(path);
    A::LoadContext context(A::AssetId("test.sky"), path, bytes.size());
    auto loaded = loader.Load(bytes, settings, context);
    REQUIRE_MESSAGE(static_cast<bool>(loaded), path << ": " << (loaded ? std::string() : loaded.error().message));
    return std::move(*loaded);
}

struct Texel final {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
};

// The panorama's (black_hole_sky.hlsl): across and down from its top left corner, in texels.
M::Vec3 DirectionAt(const I::HdrPixels& of, const float x, const float y) {
    const float round = 2.0F * kPi * (x / static_cast<float>(of.width) - 0.5F);
    const float down = kPi * y / static_cast<float>(of.height);
    return {std::sin(down) * std::cos(round), std::cos(down), -std::sin(down) * std::sin(round)};
}

double NumberOf(const present::SkyLook& look, const std::string& name) {
    const auto found = std::find_if(look.numbers.begin(), look.numbers.end(), [&name](const present::SkyNumbers& n) { return n.name == name; });
    REQUIRE_MESSAGE(found != look.numbers.end(), name);
    return found->values.at(0);
}

// The sun, both sides of where the picture meets itself, and rings round the hole (its middle, disc, ring, beams and
// what it bends), but for the poles, where a texel is no square.
std::vector<Texel> PointsOf(const I::HdrPixels& light, const Texel sun, const float yaw, const float elevation) {
    std::vector<Texel> points{sun};
    for (const std::uint32_t y : {20U, 40U, 56U, 66U}) {
        points.push_back({0, y});
        points.push_back({light.width - 1, y});
    }
    const M::Vec3 hole{std::cos(elevation) * std::sin(yaw), std::sin(elevation), std::cos(elevation) * std::cos(yaw)};
    const M::Vec3 right{std::cos(yaw), 0.0F, -std::sin(yaw)};
    const M::Vec3 up = M::Cross(hole, right);
    for (const float away : {0.0F, 3.0F, 6.0F, 9.0F, 12.0F, 16.0F, 22.0F, 34.0F, 50.0F, 80.0F, 120.0F}) {
        for (const float round : {20.0F, 110.0F, 200.0F, 290.0F}) {
            const M::Vec3 d = hole * std::cos(away * kDegree) +
                              (up * std::cos(round * kDegree) + right * std::sin(round * kDegree)) * std::sin(away * kDegree);
            const float x = (0.5F + std::atan2(-d.z, d.x) / (2.0F * kPi)) * static_cast<float>(light.width);
            const float y = std::acos(std::clamp(d.y, -1.0F, 1.0F)) / kPi * static_cast<float>(light.height);
            const Texel at{static_cast<std::uint32_t>(x) % light.width, static_cast<std::uint32_t>(y)};
            if (at.y >= 8 && at.y < light.height - 8) points.push_back(at);
        }
    }
    return points;
}

// A pass whose viewport is the square of directions of that middle and half sides, seen from the middle of the world.
R::Pass3D PassOf(const M::Vec3 middle, const M::Vec3 across, const M::Vec3 upward, const std::uint32_t place, const float exposure, R::ExtractedMaterial material,
                 const std::uint32_t pixels = kSide) {
    R::Pass3D pass;
    pass.viewport = R::PixelRect{place % kColumns * pixels, place / kColumns * pixels, pixels, pixels};
    // Clip x and y along the square's sides (row vectors); z is the shader's own.
    const M::Vec3 toX = across * (1.0F / M::Dot(across, across));
    const M::Vec3 toY = upward * (1.0F / M::Dot(upward, upward));
    pass.clipFromWorld.values = {toX.x, toY.x, 0.0F, 0.0F, toX.y, toY.y, 0.0F, 0.0F, toX.z, toY.z, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    for (const std::array<float, 2> corner : {std::array{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}}) {
        pass.vertices.push_back({middle + across * corner[0] + upward * corner[1], {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F}});
    }
    pass.indices = {0, 1, 2, 0, 2, 3};
    pass.instances = {R::Instance3D{}};
    R::Draw3D draw;
    draw.indexCount = 6;
    draw.instanceCount = 1;
    draw.depthWrite = false;
    pass.draws = {draw};
    pass.materials = {std::move(material)};
    pass.lighting.exposure = exposure;
    return pass;
}
// ... of one texel's directions.
R::Pass3D PassOf(const I::HdrPixels& light, const Texel at, const std::uint32_t place, const float exposure, R::ExtractedMaterial material) {
    const float x = static_cast<float>(at.x);
    const float y = static_cast<float>(at.y);
    return PassOf(DirectionAt(light, x + 0.5F, y + 0.5F), (DirectionAt(light, x + 1.0F, y + 0.5F) - DirectionAt(light, x, y + 0.5F)) * 0.5F,
                  (DirectionAt(light, x + 0.5F, y) - DirectionAt(light, x + 0.5F, y + 1.0F)) * 0.5F, place, exposure, std::move(material));
}

using Squares = std::vector<std::vector<std::uint8_t>>;

// The shipped sky, its material and its pictures, ready to be drawn.
struct ShippedSky final {
    present::Sky sky;
    std::vector<R::NamedParameter> own;
    std::shared_ptr<const R::ShaderData> shader = std::make_shared<const R::ShaderData>(
        Loaded(R::ShaderLoader{}, {}, PVP_STAGED_CONTENT "/shaders/black_hole_sky.hlsl"));
    std::vector<I::ImageData> pictures;  // in the material file's order, each with the catalog's settings
    std::unique_ptr<G::GPUDevice> device;
    R::RenderTextures textures;
    std::size_t sent = 0;                // of the textures' operations, to the device
    R::RenderShaders shaders;
    R::ExtractedMaterial material;

    ShippedSky() {
        const std::string source = PVP_CONTENT_ROOT;
        const auto textOf = [](const std::string& path) {
            const std::vector<std::byte> bytes = Bytes(path);
            return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        };
        std::string error;
        const auto skies = present::ParseSkySettings(textOf(source + "/skies/skies.json"), error);
        REQUIRE_MESSAGE(skies, error);
        const auto found = std::find_if(skies->skies.begin(), skies->skies.end(), [](const present::Sky& s) { return s.id == "kiriyu_black_hole"; });
        REQUIRE(found != skies->skies.end());
        sky = *found;
        const R::Material3d file = Loaded(R::MaterialLoader{}, {}, source + "/skies/kiriyu_black_hole.material.json");
        own = std::get<std::vector<R::NamedParameter>>(file.parameters);
        for (const R::ShaderVariantKey key : {R::VertexKey(), R::FragmentKey(R::ColourSpace::Encoded)}) R::SetShader(material, key, shaders.Loaded(shader, key));
        material.fromContent = true;
        const auto catalog = A::ParseCatalog(textOf(source + "/asset_catalog.json"));
        REQUIRE(static_cast<bool>(catalog));
        for (const R::MaterialTexture& texture : file.textures) {
            const A::AssetId id = std::get<A::AssetRef<I::ImageData>>(texture.image).Id();
            const auto entry = std::find_if(catalog->assets.begin(), catalog->assets.end(), [&id](const A::CatalogEntry& e) { return e.id == id; });
            REQUIRE_MESSAGE(entry != catalog->assets.end(), id.Text());
            const auto settings = I::PngLoader{}.ParseSettings(entry->settings);
            REQUIRE_MESSAGE(static_cast<bool>(settings), id.Text());
            const I::ImageData& picture = pictures.emplace_back(Loaded(I::PngLoader{}, *settings, source + "/" + entry->path));
            R::TextureDesc desc{picture.Width(), picture.Height(), texture.filter, texture.format};
            desc.levels = picture.LevelCount();
            material.textures.push_back(textures.Create(desc, {picture.Bytes().begin(), picture.Bytes().end()}));
        }
        REQUIRE(pictures.size() == 4);
    }

    // As the shader has them at t2 and t3.
    const I::ImageData& Table() const { return pictures[2]; }
    const I::ImageData& Index() const { return pictures[3]; }
    float OwnNumber(const std::string& name) const {
        return static_cast<float>(std::find_if(own.begin(), own.end(), [&name](const R::NamedParameter& p) { return p.name == name; })->values.at(0));
    }
    // With those numbers; without: that one 0.
    R::ExtractedMaterial With(const std::vector<present::SkyNumbers>& look, R::MaterialReport& report, const std::string& without = "") const {
        std::vector<R::NamedParameter> numbers = own;
        for (const present::SkyNumbers& number : look) numbers.push_back({number.name, number.name == without ? std::vector<double>{0.0} : number.values});
        R::ExtractedMaterial drawn = material;
        drawn.parameters = R::PackParameters(numbers, shader->layout, report);
        return drawn;
    }
    // The passes' squares, one after another, each that many pixels wide and high, of RGBA.
    Squares Draw(std::vector<R::Pass3D> passes, const std::uint32_t side = kSide) {
        if (!device) {
            auto made = G::GPUDevice::Create(nullptr, true);
            REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : made.error().message));
            device = std::move(*made);
        }
        const std::size_t count = passes.size();
        const R::TargetSize size{kColumns * side, (static_cast<std::uint32_t>(count) + kColumns - 1) / kColumns * side};
        R::RenderCommands commands;
        commands.passes.assign(std::make_move_iterator(passes.begin()), std::make_move_iterator(passes.end()));
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        const auto image = device->Capture(textures.Pending().subspan(sent), {}, commands, shaders, size, tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(image), (image ? std::string() : image.error().message));
        REQUIRE_MESSAGE(tally.skippedDraws == 0, "[pvp-course-shader-drawn] " << tally.lastRefusal);
        sent = textures.Pending().size();
        Squares squares(count);
        for (std::size_t i = 0; i < count; ++i) {
            for (std::size_t row = 0; row < side; ++row) {
                const auto from = image->pixels.begin() + static_cast<std::ptrdiff_t>(((i / kColumns * side + row) * size.width + i % kColumns * side) * 4);
                squares[i].insert(squares[i].end(), from, from + std::ptrdiff_t{side} * 4);
            }
        }
        return squares;
    }
    // Squares of directions, their middles and half a side in degrees, as light: 1 is white. In the same places for the
    // same ones, so that what two materials draw the same is the same to the last bit on every device.
    struct View final {
        M::Vec3 way;
        double half = 0.0;
    };
    Squares Draw(const std::vector<View>& views, const R::ExtractedMaterial& drawn, const std::uint32_t pixels = kSide) {
        std::vector<R::Pass3D> passes;
        for (const View& view : views) {
            const M::Vec3 middle = M::Normalize(view.way);
            const M::Vec3 right = M::Normalize(M::Vec3{middle.z, 0.0F, -middle.x});
            const float side = std::tan(static_cast<float>(view.half) * kDegree);
            passes.push_back(PassOf(middle, right * side, M::Cross(middle, right) * side, static_cast<std::uint32_t>(passes.size()), 1.0F / OwnNumber("brightness"), drawn, pixels));
        }
        return Draw(std::move(passes), pixels);
    }
};

// A row of the table (black_hole_eyes.py, table_row).
struct Eye final {
    M::Vec3 way;
    double size = 0.0;           // half its width, degrees
    double begins = 0.0;         // how often the eyes' number has still to double as it begins to open, and as it is open
    double open = 0.0;
    int kind = 0;
    double ownX = 0.0;
    double ownY = 0.0;
    double turn = 0.0;           // of its own, radians
    bool flipped = false;

    // The direction of a place on it: 1 is half its width, from corner to corner and up over it.
    M::Vec3 At(const double along, const double over) const {
        const M::Vec3 middle = M::Normalize(way);
        const M::Vec3 right = M::Normalize(M::Vec3{middle.z, 0.0F, -middle.x});
        const double across = (std::cos(turn) * along - std::sin(turn) * over) * (flipped ? -1.0 : 1.0);
        const double up = std::sin(turn) * along + std::cos(turn) * over;
        const float degrees = static_cast<float>(size) * kDegree;
        return middle + right * (static_cast<float>(across) * degrees) + M::Cross(middle, right) * (static_cast<float>(up) * degrees);
    }
};
std::vector<Eye> EyesOf(const I::ImageData& table) {
    std::vector<Eye> eyes;
    for (std::uint32_t row = 0; row < table.Height(); ++row) {
        const std::uint8_t* at = table.Pixels().data() + std::size_t{row} * 16;
        const auto two = [at](const std::size_t from) { return (at[from] * 256.0 + at[from + 1]) / 65535.0; };
        const auto side = [&two](const std::size_t from) { return static_cast<float>(two(from) * 2.0 - 1.0); };
        const double begins = two(10) * 10.0;
        eyes.push_back({{side(0), side(2), side(4)}, two(6) * 16.0, begins, begins - at[12] / 255.0 * 2.0, at[13] % 8, at[14] / 255.0, at[15] / 255.0, two(8) * 8.0 - 4.0, at[13] >= 8});
    }
    return eyes;
}

double Between(const M::Vec3 a, const M::Vec3 b) { return static_cast<double>(std::acos(std::clamp(M::Dot(a, b), -1.0F, 1.0F)) / kDegree); }

// The shipped sky so long after the limit (seconds; before it: less than 0), and what the shader makes of an eye then.
struct Moment final {
    Moment(const ShippedSky& shipped, const double seconds, const double limit)
        : numbers(present::NumbersAt(shipped.sky.course, shipped.sky.afterLimit,
                                     static_cast<float>(1.0 + seconds / (seconds <= 0.0 ? limit : static_cast<double>(shipped.sky.afterLimit->seconds))), limit)) {
        const float above = static_cast<float>(Number("elevation")) * kDegree;
        const float yaw = shipped.OwnNumber("yaw") * kDegree;
        hole = {std::cos(above) * std::sin(yaw), std::sin(above), std::cos(above) * std::cos(yaw)};
        left = -std::log2(std::max(Number("eyes"), 1e-6));
    }
    double Number(const std::string& name) const {
        return std::find_if(numbers.begin(), numbers.end(), [&name](const present::SkyNumbers& n) { return n.name == name; })->values.at(0);
    }
    // From 0, as it begins to open, to 1, open: by its turn, and by how far the hole's edge is past it.
    double Turn(const Eye& eye) const { return (eye.begins - left) / (eye.begins - eye.open); }
    double Past(const Eye& eye) const { return (Number("radius") - 0.8 - Between(eye.way, hole) - 1.1 * eye.size) / 7.0; }
    double Opening(const Eye& eye) const { return std::min(Turn(eye), Past(eye)); }
    bool Blinks(const Eye& eye) const {
        const double every = 2.0 + 4.0 * eye.ownY;
        const double seconds = 43.92 - 2.0 * left;
        const double at = seconds / every + eye.ownX;
        const double sinceLast = (at - std::floor(at)) * every;
        // Once the time is up, at 40, none begins to.
        return seconds - sinceLast + 0.03 <= 40.0 && std::abs(sinceLast - 0.12) < 0.1;
    }

    std::vector<present::SkyNumbers> numbers;
    M::Vec3 hole;
    double left = 0.0;           // how often the eyes' number has still to double
};

// Lower than this there is no picture of the eyes: one on the edge is cut there.
bool InPictures(const Eye& eye) { return std::asin(eye.way.y) / kDegree > -12.0F; }

// The most any colour of any pixel is.
int Whitest(const std::vector<std::uint8_t>& square) {
    int most = 0;
    for (std::size_t at = 0; at < square.size(); ++at) most = at % 4 == 3 ? most : std::max<int>(most, square[at]);
    return most;
}
// The brightest red of a square, and their mean, as light.
float Most(const std::vector<std::uint8_t>& square) {
    std::uint8_t most = 0;
    for (std::size_t at = 0; at < square.size(); at += 4) most = std::max(most, square[at]);
    return M::DecodeSrgb(static_cast<float>(most) / 255.0F);
}
double Mean(const std::vector<std::uint8_t>& square) {
    double sum = 0.0;
    for (std::size_t at = 0; at < square.size(); at += 4) sum += static_cast<double>(M::DecodeSrgb(static_cast<float>(square[at]) / 255.0F));
    return sum / static_cast<double>(square.size() / 4);
}

} // namespace

TEST_CASE("sky shader: every look of the changing sky that has a light of its own is drawn as that light was computed") {
    const std::string source = PVP_CONTENT_ROOT;
    ShippedSky shipped;
    const present::Sky* sky = &shipped.sky;

    struct Square final {
        std::size_t look = 0;
        Texel at;
        M::Vec3 want;
        float scale = 0.0F;
        bool nearSun = false;
        std::size_t light = 0;
    };
    std::vector<Square> squares;
    std::vector<R::Pass3D> passes;
    std::vector<I::HdrPixels> computed;
    std::vector<R::ExtractedMaterial> materials;
    const auto pass = [&](const Square& square, const std::size_t place) {
        return PassOf(computed[square.light], square.at, static_cast<std::uint32_t>(place), square.scale / shipped.OwnNumber("brightness"), materials[square.light]);
    };
    Texel sun;
    std::vector<std::string> lights;
    for (std::size_t n = 0; n < sky->course.size(); ++n) {
        const present::SkyLook& look = sky->course[n];
        // One that has another's light looks a little different from it: black_hole_sky.py computes the first's.
        if (std::find(lights.begin(), lights.end(), look.light.diffuse) != lights.end()) continue;
        lights.push_back(look.light.diffuse);
        auto decoded = I::DecodeHdr(Bytes(source + "/skies/kiriyu_black_hole_" + std::to_string(lights.size()) + ".hdr"));
        REQUIRE(static_cast<bool>(decoded));
        computed.push_back(std::move(*decoded));
        const I::HdrPixels* light = &computed.back();
        if (n == 0) {
            const auto most = static_cast<std::uint32_t>(std::max_element(light->rgb.begin(), light->rgb.end()) - light->rgb.begin()) / 3U;
            sun = {most % light->width, most / light->width};
        }
        std::vector<std::string> given;
        for (const R::NamedParameter& number : shipped.own) given.push_back(number.name);
        for (const present::SkyNumbers& number : look.numbers) given.push_back(number.name);
        R::MaterialReport report;
        materials.push_back(shipped.With(look.numbers, report));
        // A name written wrong, or a number the shader takes that no one gives, would only show in the picture.
        CHECK_MESSAGE(report.parametersNotUsed == 0, "[pvp-course-shader-numbers] the shader has no such number: " << report.lastParameterNotUsed);
        for (const R::ShaderParameter& taken : shipped.shader->layout.parameters) {
            CHECK_MESSAGE(std::find(given.begin(), given.end(), taken.name) != given.end(),
                          "[pvp-course-shader-numbers] look " << n + 1 << " gives no " << taken.name);
        }
        for (const Texel at : PointsOf(*light, sun, shipped.OwnNumber("yaw") * kDegree, static_cast<float>(NumberOf(look, "elevation")) * kDegree)) {
            const float* rgb = light->rgb.data() + std::size_t{at.y * light->width + at.x} * 3;
            const float most = std::clamp(std::max({rgb[0], rgb[1], rgb[2]}), kDark, kBright);
            const float dx = static_cast<float>(at.x) - static_cast<float>(sun.x);
            const float dy = static_cast<float>(at.y) - static_cast<float>(sun.y);
            squares.push_back({n, at, {rgb[0], rgb[1], rgb[2]}, kDrawnAt / most, dx * dx + dy * dy < 50.0F, computed.size() - 1});
            passes.push_back(pass(squares.back(), squares.size() - 1));
        }
    }
    REQUIRE((lights.size() >= 7 && squares.size() > lights.size() * 40));

    std::vector<std::vector<std::uint8_t>> images = shipped.Draw(std::move(passes));
    // A place brighter than the picture holds (a bright thin ring across a dark texel) counts as less than it is: those
    // squares once more, darker. By the sun nothing above kBright is compared.
    std::vector<std::size_t> cut;
    std::vector<R::Pass3D> again;
    for (std::size_t i = 0; i < squares.size(); ++i) {
        if (squares[i].nearSun || Whitest(images[i]) < 255) continue;
        squares[i].scale *= kDrawnAt;
        cut.push_back(i);
        again.push_back(pass(squares[i], cut.size() - 1));
    }
    if (!again.empty()) {
        const Squares darker = shipped.Draw(std::move(again));
        for (std::size_t n = 0; n < cut.size(); ++n) images[cut[n]] = darker[n];
    }
    std::array<float, 2> furthest{};
    for (std::size_t i = 0; i < squares.size(); ++i) {
        const Square& square = squares[i];
        std::array<float, 3> sum{};
        for (std::uint32_t pixel = 0; pixel < kSide * kSide; ++pixel) {
            for (std::size_t c = 0; c < 3; ++c) sum[c] += M::DecodeSrgb(static_cast<float>(images[i][pixel * 4 + c]) / 255.0F);
        }
        const std::array<float, 3> want{square.want.x, square.want.y, square.want.z};
        for (std::size_t c = 0; c < 3; ++c) {
            const float got = std::min(sum[c] / static_cast<float>(kSide * kSide) / square.scale, kBright);
            const float most = std::clamp(std::max({want[0], want[1], want[2]}), kDark, kBright);
            const float off = std::abs(got - std::min(want[c], kBright)) / most;
            furthest[square.nearSun ? 0 : 1] = std::max(furthest[square.nearSun ? 0 : 1], off);
            CHECK_MESSAGE(off <= (square.nearSun ? kNearSun : kElsewhere), "[pvp-course-shader] look " << square.look + 1 << ", texel (" << square.at.x
                              << ", " << square.at.y << "), channel " << c << ": " << got << ", computed " << want[c]);
        }
    }
    MESSAGE("furthest off, of the texel's light: near the sun " << furthest[0] << ", elsewhere " << furthest[1]);
}

TEST_CASE("sky shader: the eyes' pictures belong together: each eye is in the index, opens within the hole's surge, and the index names no other") {
    const ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    const std::span<const std::uint8_t> names = shipped.Index().Pixels();
    REQUIRE(eyes.size() > 100);
    for (std::size_t n = 0; n < eyes.size(); ++n) {
        CHECK_MESSAGE((eyes[n].begins < 8.5 && eyes[n].begins > eyes[n].open && eyes[n].open > 0.0), "[pvp-eyes-table] eye " << n << " opens from " << eyes[n].begins << " to " << eyes[n].open);
        CHECK_MESSAGE(M::Length(eyes[n].way) == doctest::Approx(1.0).epsilon(0.001), "[pvp-eyes-table] eye " << n);
    }
    std::vector<int> places(eyes.size() + 1);
    for (std::size_t at = 0; at < names.size(); at += 2) {
        const std::size_t named = std::size_t{names[at]} * 256 + names[at + 1];
        REQUIRE_MESSAGE(named <= eyes.size(), "[pvp-eyes-index] no eye " << named);
        ++places[named];
    }
    for (std::size_t n = 1; n < places.size(); ++n) CHECK_MESSAGE(places[n] > 0, "[pvp-eyes-index] eye " << n << " is nowhere");
}

TEST_CASE("sky shader: the eyes are in the hole and nowhere else, none before the first of them, and shut at the end") {
    ShippedSky shipped;
    R::MaterialReport report;
    // All over the sky, down to 10 degrees under the horizon, a pixel about a degree: where each looks.
    constexpr std::uint32_t kPixels = 24;
    std::vector<ShippedSky::View> views;
    std::vector<M::Vec3> ways;
    for (const float up : {5.0F, 35.0F, 65.0F, 90.0F}) {
        for (int round = 0; round < (up < 90.0F ? 360 : 30); round += 30) {
            const float a = std::min(up, 89.9F) * kDegree;
            const float b = static_cast<float>(round) * kDegree;
            const M::Vec3 middle{std::cos(a) * std::sin(b), std::sin(a), std::cos(a) * std::cos(b)};
            const M::Vec3 right = M::Normalize(M::Vec3{middle.z, 0.0F, -middle.x});
            views.push_back({middle, 15.0});
            for (std::uint32_t pixel = 0; pixel < kPixels * kPixels; ++pixel) {
                const float x = (static_cast<float>(pixel % kPixels) + 0.5F) / static_cast<float>(kPixels) * 2.0F - 1.0F;
                const float y = 1.0F - (static_cast<float>(pixel / kPixels) + 0.5F) / static_cast<float>(kPixels) * 2.0F;
                ways.push_back(M::Normalize(middle + (right * x + M::Cross(middle, right) * y) * std::tan(15.0F * kDegree)));
            }
        }
    }
    const double all = shipped.sky.afterLimit->seconds;
    for (const double limit : {900.0, 120.0}) {
        for (const double seconds : {-20.0, -14.0, -8.0, -3.0, 0.0, 3.5, all - 0.5, all - 0.05}) {
            CAPTURE(limit);
            CAPTURE(seconds);
            const Moment now(shipped, seconds, limit);
            const Squares with = shipped.Draw(views, shipped.With(now.numbers, report), kPixels);
            const Squares bare = shipped.Draw(views, shipped.With(now.numbers, report, "eyes"), kPixels);
            std::size_t seen = 0;
            std::size_t outside = 0;
            for (std::size_t at = 0; at < ways.size(); ++at) {
                const std::size_t square = at / (kPixels * kPixels);
                const std::size_t byte = at % (kPixels * kPixels) * 4;
                if (std::equal(&with[square][byte], &with[square][byte] + 4, &bare[square][byte])) continue;
                ++seen;
                outside += Between(ways[at], now.hole) > now.Number("radius") ? 1 : 0;
            }
            CHECK_MESSAGE(outside == 0, "[pvp-eyes-in-hole] " << outside << " places outside it");
            if (seconds < -13.0) CHECK_MESSAGE(seen == 0, "[pvp-eyes-in-hole] " << seen << " places before the first");
            if (seconds > all - 0.1) {
                for (const auto& square : with) CHECK_MESSAGE(Whitest(square) == 0, "[pvp-eyes-shut] all black at the end: " << Whitest(square));
            }
            if (limit == 900.0 && seconds > -13.0 && seconds < all - 0.1) CHECK_MESSAGE(seen > (seconds < -4.0 ? 100U : 2000U), "[pvp-eyes-seen] in " << seen << " places");
        }
    }
}

// Where a viewer is looked at from: the middle of the eye, and 0.08 of its half width about it. A pupil there covers it; a
// stroke that crosses it does not, but a ring is three strokes side by side: of the eyes that look aside only those with
// a blot for a pupil. Not one that is shut just then or not yet open.
TEST_CASE("sky shader: the eyes look aside until the time is over and then all at the viewer") {
    ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    R::MaterialReport report;
    const auto blot = [](const Eye& eye) { return eye.kind == 1 || eye.kind == 4 || eye.kind == 6; };
    double dark = 0.0;
    double lit = 1.0;
    std::vector<double> moments{-4.0, -3.1, -2.2, -1.3, -0.4, 0.0};
    // None shuts from then on: a blink takes a fifth of a second.
    // Until they shake, that is: then the pupils are where they jump to.
    for (double seconds = 1.25; Moment(shipped, seconds, 900.0).Number("eyes_shake") == 0.0; seconds += 0.15) moments.push_back(seconds);
    std::size_t turn = 0;
    for (const double seconds : moments) {
        CAPTURE(seconds);
        const Moment now(shipped, seconds, 900.0);
        // Then a third of them at a time, by turns: each is looked at every 0.45 s.
        if (seconds > 0.0) ++turn;
        std::vector<std::size_t> open;
        std::vector<ShippedSky::View> views;
        for (std::size_t n = 0; n < eyes.size(); ++n) {
            if (now.Opening(eyes[n]) < 1.0 || now.Blinks(eyes[n]) || !InPictures(eyes[n]) || (!blot(eyes[n]) && seconds <= 0.0)) continue;
            if (seconds > 0.0 && (n + turn) % 3 != 0) continue;
            open.push_back(n);
            views.push_back({eyes[n].way, 0.08 * eyes[n].size});
        }
        REQUIRE_MESSAGE(open.size() >= 3, "[pvp-eyes-seen] " << open.size() << " are open");
        const Squares squares = shipped.Draw(views, shipped.With(now.numbers, report));
        for (std::size_t i = 0; i < open.size(); ++i) {
            const double light = Mean(squares[i]);
            if (seconds <= 0.0) dark = std::max(dark, light);
            else if (blot(eyes[open[i]])) lit = std::min(lit, light);
            if (seconds <= 0.0) CHECK_MESSAGE(light < 0.5, "[pvp-eyes-aside] eye " << open[i] << " looks at the viewer: " << light);
            else CHECK_MESSAGE(light > (blot(eyes[open[i]]) ? 0.6 : 0.2), "[pvp-eyes-at-viewer] eye " << open[i] << " looks past the viewer: " << light);
        }
    }
    // Nor while they turn: the upper lid of every one is up.
    for (double seconds = 0.2; seconds < 1.3; seconds += 0.1) {
        CAPTURE(seconds);
        const Moment now(shipped, seconds, 900.0);
        std::vector<ShippedSky::View> views;
        for (const Eye& eye : eyes) {
            if (now.Opening(eye) >= 1.0 && InPictures(eye)) views.push_back({eye.At(0.0, 0.57), 0.14 * eye.size});
        }
        const Squares squares = shipped.Draw(views, shipped.With(now.numbers, report));
        for (std::size_t i = 0; i < views.size(); ++i) CHECK_MESSAGE(Most(squares[i]) > 0.3F, "[pvp-eyes-no-blink] " << Most(squares[i]) << " of " << views.size() << " eyes, on one's lid");
    }
    MESSAGE("the lightest middle of one that looks aside " << dark << ", the darkest of one that looks at the viewer " << lit);
}

// Where one of the two is so and the other is not, the eye is not there yet; but not where one that is there reaches it.
TEST_CASE("sky shader: each eye opens in its turn, the first about 11 seconds before the limit, and once the hole's edge is past all of it") {
    ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    R::MaterialReport report;
    int beforeTurn = 0;
    int beforeEdge = 0;
    int first = 0;
    for (const double limit : {900.0, 120.0}) {
        // One that is open is looked at twice: it has opened.
        std::vector<int> looked(eyes.size());
        for (double seconds = -12.0; seconds <= 2.0; seconds += 0.5) {
            CAPTURE(limit);
            CAPTURE(seconds);
            const Moment now(shipped, seconds, limit);
            std::vector<bool> there;
            std::vector<ShippedSky::View> views;
            for (std::size_t n = 0; n < eyes.size(); ++n) {
                const Eye& eye = eyes[n];
                const bool early = now.Turn(eye) < -0.05 && now.Past(eye) > 0.45;
                const bool outside = now.Turn(eye) > 0.45 && now.Past(eye) < -0.05 && Between(eye.way, now.hole) + 0.6 * eye.size < now.Number("radius") - 1.0;
                const bool open = now.Opening(eye) > 0.5 && InPictures(eye);
                const bool reached = std::any_of(eyes.begin(), eyes.end(), [&](const Eye& other) {
                    return now.Opening(other) > 0.0 && Between(eye.way, other.way) < 2.4 * other.size + eye.size;
                });
                if (!open && (reached || (!early && !outside))) continue;
                if (open && ++looked[n] > 2) continue;
                there.push_back(open);
                views.push_back({eye.way, 0.6 * eye.size});
                if (!open) (early ? beforeTurn : beforeEdge) += 1;
                if (open && seconds < -10.0) ++first;
            }
            if (views.empty()) continue;
            const Squares with = shipped.Draw(views, shipped.With(now.numbers, report));
            const Squares bare = shipped.Draw(views, shipped.With(now.numbers, report, "eyes"));
            for (std::size_t n = 0; n < views.size(); ++n) {
                const float light = Most(with[n]) - Most(bare[n]);
                // The dim ones behind are 0.085 at most.
                if (there[n]) CHECK_MESSAGE(Most(with[n]) > 0.3F, "[pvp-eyes-open] only " << Most(with[n]) << " of one that is open");
                else CHECK_MESSAGE(light < 0.1F, "[pvp-eyes-in-turn] " << light << " of one that is not there yet");
            }
        }
    }
    CHECK_MESSAGE((beforeTurn >= 10 && beforeEdge >= 10 && first >= 1), "[pvp-eyes-in-turn] " << beforeTurn << " before their turn, " << beforeEdge << " before the edge, " << first << " of the first");
}

// On single eyes: a square at each corner, on the wide lids, and over them where the lashes are.
TEST_CASE("sky shader: an eye cracks open, a line all at once that splits up and down, the lashes last, and shuts the same way") {
    ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    R::MaterialReport report;
    enum class Stage { Line, Split, Open, Shutting };
    std::array<int, 4> seen{};
    // How often each has been looked at at each stage: three times are enough.
    std::vector<std::array<int, 4>> looked(eyes.size());
    int lashes = 0;
    for (double seconds = -11.0; seconds <= -0.5; seconds += 0.125) {
        CAPTURE(seconds);
        const Moment now(shipped, seconds, 900.0);
        for (const bool shutting : {false, true}) {
            std::vector<present::SkyNumbers> numbers = now.numbers;
            if (shutting) std::find_if(numbers.begin(), numbers.end(), [](const present::SkyNumbers& n) { return n.name == "eyes_shut"; })->values.at(0) = 0.8F;
            std::vector<Stage> stages;
            std::vector<ShippedSky::View> views;
            for (const Eye& eye : eyes) {
                const double opening = now.Opening(eye);
                const bool alone = std::none_of(eyes.begin(), eyes.end(), [&](const Eye& other) {
                    return &other != &eye && now.Opening(other) > 0.0 && Between(eye.way, other.way) < 1.5 * (other.size + eye.size);
                });
                const bool line = opening > 0.1 && opening < 0.24;
                const bool split = opening > 0.63 && opening < 0.71;
                if (!alone || now.Blinks(eye) || !InPictures(eye) || (shutting ? opening < 1.0 : !line && !split && opening < 1.0)) continue;
                const Stage stage = shutting ? Stage::Shutting : line ? Stage::Line : split ? Stage::Split : Stage::Open;
                if (++looked[static_cast<std::size_t>(&eye - eyes.data())][static_cast<std::size_t>(stage)] > 3) continue;
                stages.push_back(stage);
                ++seen[static_cast<std::size_t>(stages.back())];
                for (const std::array<double, 2> at : {std::array{-0.7, 0.03}, {0.7, 0.03}, {0.0, 0.57}, {0.0, -0.40}, {0.0, 1.0}}) views.push_back({eye.At(at[0], at[1]), 0.14 * eye.size});
            }
            if (views.empty()) continue;
            const Squares with = shipped.Draw(views, shipped.With(numbers, report));
            const Squares bare = shipped.Draw(views, shipped.With(numbers, report, "eyes"));
            for (std::size_t i = 0; i < stages.size(); ++i) {
                const auto light = [&](const std::size_t place) { return Most(with[i * 5 + place]) - Most(bare[i * 5 + place]); };
                const bool shut = stages[i] == Stage::Line || stages[i] == Stage::Shutting;
                if (shut) CHECK_MESSAGE(std::min(light(0), light(1)) > 0.2F, "[pvp-eyes-line] " << light(0) << " and " << light(1) << " at its corners");
                // The dim ones behind are 0.085 at most.
                if (shut) CHECK_MESSAGE(std::max(light(2), light(3)) < 0.1F, "[pvp-eyes-line] " << light(2) << " over and " << light(3) << " under the line");
                else CHECK_MESSAGE(std::min(light(2), light(3)) > 0.2F, "[pvp-eyes-split] " << light(2) << " and " << light(3) << " on its lids");
                if (stages[i] != Stage::Open) CHECK_MESSAGE(light(4) < 0.1F, "[pvp-eyes-lashes-last] " << light(4) << " where the lashes will be");
                else lashes += light(4) > 0.2F ? 1 : 0;
            }
        }
    }
    CHECK_MESSAGE((*std::min_element(seen.begin(), seen.end()) >= 3 && lashes >= 3),
                  "[pvp-eyes-seen] lines " << seen[0] << ", split " << seen[1] << ", open " << seen[2] << ", shutting " << seen[3] << ", with lashes " << lashes);
}

// The user chose these (2026-12-30): red, then of three colours that come apart; before and after it nothing moves.
TEST_CASE("sky shader: at the end the eyes shake, their red, green and blue apart, without a flicker of the whole, and stand still before and after") {
    ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    R::MaterialReport report;
    const double all = shipped.sky.afterLimit->seconds;
    // A pixel is a tenth of half an eye's width; one in five of them: a software GPU takes long.
    constexpr std::uint32_t kPixels = 32;
    constexpr double kHalf = 1.6;
    std::size_t open = 0;
    std::vector<ShippedSky::View> views;
    for (const Eye& eye : eyes) {
        if (!InPictures(eye) || Moment(shipped, all - 1.2, 900.0).Opening(eye) < 1.0) continue;
        if (open++ % 5 == 0) views.push_back({eye.way, kHalf * eye.size});
    }
    REQUIRE_MESSAGE(views.size() > 20, "[pvp-eyes-seen] " << views.size());
    const auto at = [&](const double seconds) { return shipped.Draw(views, shipped.With(Moment(shipped, seconds, 900.0).numbers, report), kPixels); };
    std::array<double, 256> lightOf{};
    for (std::size_t n = 0; n < lightOf.size(); ++n) lightOf[n] = static_cast<double>(M::DecodeSrgb(static_cast<float>(n) / 255.0F));
    // Of a colour: its light in all of it, and how far to the right of the eyes' middles it is, in half widths, on the mean.
    struct Colour final {
        double light = 0.0;
        double aside = 0.0;
    };
    const auto colour = [&](const Squares& squares, const std::size_t which) {
        Colour sum;
        for (const auto& square : squares) {
            for (std::size_t pixel = 0; pixel < std::size_t{kPixels} * kPixels; ++pixel) {
                const double light = lightOf[square[pixel * 4 + which]];
                const double x = ((static_cast<double>(pixel % kPixels) + 0.5) / kPixels * 2.0 - 1.0) * kHalf;
                sum.light += light;
                sum.aside += light * x;
            }
        }
        if (sum.light > 0.0) sum.aside /= sum.light;
        return sum;
    };
    const Squares still = at(all - 4.4);
    CHECK_MESSAGE((colour(still, 0).light > 100.0 && colour(still, 1).light < 0.01 * colour(still, 0).light && colour(still, 2).light < 0.01 * colour(still, 0).light), "[pvp-eyes-red] red alone before it");
    CHECK_MESSAGE(still == at(all - 3.6), "[pvp-eyes-still] a second before it");
    const Squares shaken = at(all - 1.2);
    // A twentieth of a second later, as far apart as before: only the places have jumped (less, and it is the other colours, which the tonemapping mixes in).
    std::vector<present::SkyNumbers> later = Moment(shipped, all - 1.15, 900.0).numbers;
    std::ranges::find(later, "eyes_shake", &present::SkyNumbers::name)->values = {Moment(shipped, all - 1.2, 900.0).Number("eyes_shake")};
    const Squares next = shipped.Draw(views, shipped.With(later, report), kPixels);
    std::size_t jumped = 0;
    for (std::size_t n = 0; n < next.size(); ++n) jumped += std::abs(colour({next[n]}, 2).aside - colour({shaken[n]}, 2).aside) > 0.012 ? 1 : 0;
    CHECK_MESSAGE(jumped * 2 > next.size(), "[pvp-eyes-shake] " << jumped << " of " << next.size());
    const std::array<Colour, 3> apart{colour(shaken, 0), colour(shaken, 1), colour(shaken, 2)};
    CHECK_MESSAGE((apart[1].light > 0.3 * apart[0].light && apart[2].light > 0.3 * apart[0].light), "[pvp-eyes-apart] " << apart[0].light << ", " << apart[1].light << ", " << apart[2].light);
    // As far as the user settled on, not half as far, which still looks like a shake (0.077 and 0.079 as shipped).
    CHECK_MESSAGE((apart[0].aside + 0.065 < apart[2].aside && apart[2].aside + 0.065 < apart[1].aside), "[pvp-eyes-apart] " << apart[0].aside << ", " << apart[2].aside << ", " << apart[1].aside);
    CHECK_MESSAGE(at(all - 0.98) == at(all - 0.87), "[pvp-eyes-still] as it is over");
    // The places jump 20 times a second; the light of all of it, as bright as it is seen, does not: it goes up once, as green
    // and blue come, and not at once.
    double before = 0.0;
    for (double seconds = all - 3.5; seconds < all - 0.9; seconds += 0.05) {
        const Squares now = at(seconds);
        const double light = 0.2126 * colour(now, 0).light + 0.7152 * colour(now, 1).light + 0.0722 * colour(now, 2).light;
        if (before > 0.0) CHECK_MESSAGE((light / before > 0.9 && light / before < 1.1), "[pvp-eyes-flicker] " << light / before << " at " << seconds);
        before = light;
    }
}

TEST_CASE("sky shader: of two eyes that overlap both are drawn, some bleed, and dim ones show between them") {
    ShippedSky shipped;
    const std::vector<Eye> eyes = EyesOf(shipped.Table());
    R::MaterialReport report;
    const Moment now(shipped, 2.6, 900.0);
    const R::ExtractedMaterial drawn = shipped.With(now.numbers, report);

    // Which of the two the index names first makes no difference. Nowhere it names none: the dim ones alone.
    const I::ImageData& index = shipped.Index();
    std::vector<std::uint8_t> names(index.Bytes().begin(), index.Bytes().end());
    std::vector<ShippedSky::View> both;
    std::vector<ShippedSky::View> none;
    const auto isOpen = [&](const std::size_t name) { return name > 0 && now.Opening(eyes[name - 1]) >= 1.0; };
    for (std::size_t at = 0; at < names.size(); at += 4) {
        const std::size_t one = std::size_t{names[at]} * 256 + names[at + 1];
        const std::size_t other = std::size_t{names[at + 2]} * 256 + names[at + 3];
        std::swap_ranges(&names[at], &names[at] + 2, &names[at] + 2);
        const std::size_t texel = at / 4;
        // The panorama's: from straight up to 102 degrees under it.
        const float round = 2.0F * kPi * ((static_cast<float>(texel % index.Width()) + 0.5F) / static_cast<float>(index.Width()) - 0.5F);
        const float down = 102.0F * kDegree * (static_cast<float>(texel / index.Width()) + 0.5F) / static_cast<float>(index.Height());
        const ShippedSky::View view{{std::sin(down) * std::sin(round), std::cos(down), std::sin(down) * std::cos(round)}, 0.3};
        if (texel % 211 == 0 && one == 0 && down < 1.0F) none.push_back(view);
        if (texel % 241 == 0 && isOpen(one) && isOpen(other)) both.push_back(view);
    }
    REQUIRE_MESSAGE((both.size() > 50 && none.size() > 50), "[pvp-eyes-overlap] " << both.size() << ", " << none.size());
    R::ExtractedMaterial otherWayRound = drawn;
    otherWayRound.textures[3] = shipped.textures.Create({index.Width(), index.Height(), R::TextureFilter::Nearest, R::TextureFormat::Rgba8Unorm}, std::move(names));
    const Squares squares = shipped.Draw(both, drawn);
    const Squares again = shipped.Draw(both, otherWayRound);
    for (std::size_t n = 0; n < both.size(); ++n) CHECK_MESSAGE(squares[n] == again[n], "[pvp-eyes-overlap] place " << n);

    const Squares between = shipped.Draw(none, drawn);
    const auto dim = std::count_if(between.begin(), between.end(), [](const std::vector<std::uint8_t>& square) { return Most(square) > 0.004F; });
    CHECK_MESSAGE(static_cast<std::size_t>(dim) * 4 > none.size(), "[pvp-eyes-dim] in " << dim << " of " << none.size() << " places");

    // The blood is under the eye.
    std::vector<ShippedSky::View> under;
    for (const Eye& eye : eyes) {
        if (eye.kind > 2 || now.Opening(eye) < 1.0 || std::asin(eye.way.y) / kDegree < 0.0F) continue;
        const M::Vec3 up = M::Normalize(M::Cross(eye.way, M::Normalize(M::Vec3{eye.way.z, 0.0F, -eye.way.x})));
        under.push_back({eye.way - up * (1.0F * std::tan(static_cast<float>(eye.size) * kDegree)), 0.4 * eye.size});
    }
    const Squares run = shipped.Draw(under, drawn);
    const auto bleeds = std::count_if(run.begin(), run.end(), [](const std::vector<std::uint8_t>& square) { return Most(square) > 0.3F; });
    CHECK_MESSAGE((under.size() > 20 && static_cast<std::size_t>(bleeds) * 10 > under.size() * 8), "[pvp-eyes-blood] " << bleeds << " of " << under.size());
    MESSAGE(both.size() << " overlaps, " << dim << " of " << none.size() << " dim, " << bleeds << " of " << under.size() << " bleed");
}
