#include "engine/image/Mips.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Image {
namespace {

// The 8-bit sRGB transfer (IEC 61966-2-1) to 16-bit linear light: round(65535 * linear(b / 255)).
constexpr std::array<std::uint16_t, 256> kSrgbToLinear16{
    0, 20, 40, 60, 80, 99, 119, 139, 159, 179, 199, 219, 241, 264, 288, 313,
    340, 367, 396, 427, 458, 491, 526, 562, 599, 637, 677, 718, 761, 805, 851, 898,
    947, 997, 1048, 1101, 1156, 1212, 1270, 1330, 1391, 1453, 1517, 1583, 1651, 1720, 1790, 1863,
    1937, 2013, 2090, 2170, 2250, 2333, 2418, 2504, 2592, 2681, 2773, 2866, 2961, 3058, 3157, 3258,
    3360, 3464, 3570, 3678, 3788, 3900, 4014, 4129, 4247, 4366, 4488, 4611, 4736, 4864, 4993, 5124,
    5257, 5392, 5530, 5669, 5810, 5953, 6099, 6246, 6395, 6547, 6700, 6856, 7014, 7174, 7335, 7500,
    7666, 7834, 8004, 8177, 8352, 8528, 8708, 8889, 9072, 9258, 9445, 9635, 9828, 10022, 10219, 10417,
    10619, 10822, 11028, 11235, 11446, 11658, 11873, 12090, 12309, 12530, 12754, 12980, 13209, 13440, 13673, 13909,
    14146, 14387, 14629, 14874, 15122, 15371, 15623, 15878, 16135, 16394, 16656, 16920, 17187, 17456, 17727, 18001,
    18277, 18556, 18837, 19121, 19407, 19696, 19987, 20281, 20577, 20876, 21177, 21481, 21787, 22096, 22407, 22721,
    23038, 23357, 23678, 24002, 24329, 24658, 24990, 25325, 25662, 26001, 26344, 26688, 27036, 27386, 27739, 28094,
    28452, 28813, 29176, 29542, 29911, 30282, 30656, 31033, 31412, 31794, 32179, 32567, 32957, 33350, 33745, 34143,
    34544, 34948, 35355, 35764, 36176, 36591, 37008, 37429, 37852, 38278, 38706, 39138, 39572, 40009, 40449, 40891,
    41337, 41785, 42236, 42690, 43147, 43606, 44069, 44534, 45002, 45473, 45947, 46423, 46903, 47385, 47871, 48359,
    48850, 49344, 49841, 50341, 50844, 51349, 51858, 52369, 52884, 53401, 53921, 54445, 54971, 55500, 56032, 56567,
    57105, 57646, 58190, 58737, 59287, 59840, 60396, 60955, 61517, 62082, 62650, 63221, 63795, 64372, 64952, 65535,
};

// kSrgbToLinear16's inverse: the byte of a 16-bit linear value v is the last b whose threshold is at most v, the
// threshold of b being the smallest v that encodes to at least b - 0.5 (so the byte is the nearest one in sRGB).
constexpr std::array<std::uint16_t, 256> kLinear16ToSrgbThreshold{
    0, 10, 30, 50, 70, 90, 110, 130, 150, 170, 189, 209, 230, 253, 276, 301,
    327, 354, 382, 412, 443, 475, 509, 544, 580, 618, 657, 698, 740, 783, 828, 875,
    923, 972, 1023, 1075, 1129, 1185, 1242, 1300, 1360, 1422, 1486, 1551, 1617, 1685, 1755, 1827,
    1900, 1975, 2052, 2130, 2210, 2292, 2376, 2461, 2548, 2637, 2727, 2820, 2914, 3010, 3108, 3208,
    3309, 3412, 3518, 3625, 3734, 3844, 3957, 4072, 4188, 4307, 4427, 4550, 4674, 4800, 4928, 5059,
    5191, 5325, 5461, 5599, 5740, 5882, 6026, 6173, 6321, 6471, 6624, 6778, 6935, 7094, 7255, 7418,
    7583, 7750, 7919, 8091, 8265, 8440, 8618, 8798, 8981, 9165, 9352, 9541, 9732, 9925, 10121, 10318,
    10518, 10720, 10925, 11132, 11341, 11552, 11765, 11981, 12199, 12420, 12643, 12868, 13095, 13325, 13557, 13791,
    14028, 14267, 14508, 14752, 14998, 15247, 15498, 15751, 16007, 16265, 16525, 16788, 17054, 17321, 17592, 17864,
    18139, 18417, 18697, 18980, 19264, 19552, 19842, 20134, 20429, 20727, 21027, 21329, 21634, 21942, 22252, 22564,
    22880, 23197, 23518, 23840, 24166, 24494, 24824, 25158, 25493, 25832, 26173, 26516, 26862, 27211, 27563, 27917,
    28273, 28633, 28995, 29359, 29727, 30097, 30469, 30845, 31223, 31603, 31987, 32373, 32762, 33153, 33547, 33944,
    34344, 34747, 35152, 35560, 35970, 36384, 36800, 37219, 37640, 38065, 38492, 38922, 39355, 39790, 40229, 40670,
    41114, 41561, 42011, 42463, 42918, 43377, 43838, 44301, 44768, 45238, 45710, 46185, 46663, 47144, 47628, 48115,
    48605, 49097, 49593, 50091, 50592, 51096, 51604, 52114, 52627, 53142, 53661, 54183, 54708, 55235, 55766, 56300,
    56836, 57376, 57918, 58464, 59012, 59564, 60118, 60675, 61236, 61799, 62366, 62935, 63508, 64083, 64662, 65244,
};

std::uint8_t EncodeSrgb(const std::uint32_t linear16) noexcept {
    const auto at = std::upper_bound(kLinear16ToSrgbThreshold.begin(), kLinear16ToSrgbThreshold.end(), linear16);
    return static_cast<std::uint8_t>(at - kLinear16ToSrgbThreshold.begin() - 1);
}

std::uint8_t EncodeLinear(const std::uint32_t value16) noexcept {
    return static_cast<std::uint8_t>((value16 * 255u + 32767u) / 65535u);
}

// The source pixels a destination pixel at d (of dCount) covers along one axis of sCount pixels: [first, end).
struct Span final {
    std::uint32_t first;
    std::uint32_t end;
};

Span Covered(const std::uint32_t d, const std::uint32_t dCount, const std::uint32_t sCount) noexcept {
    const std::uint32_t first = std::min(2 * d, sCount - 1);
    const std::uint32_t end = d + 1 == dCount ? sCount : std::min(2 * d + 2, sCount);
    return {first, end};
}

// A level as 16-bit values per channel, R, G, B, A.
using Level16 = std::vector<std::uint16_t>;

Level16 Downsample(const Level16& source, const std::uint32_t sw, const std::uint32_t sh, const std::uint32_t dw,
                   const std::uint32_t dh) {
    Level16 out(std::size_t{dw} * dh * 4);
    for (std::uint32_t y = 0; y < dh; ++y) {
        const Span rows = Covered(y, dh, sh);
        for (std::uint32_t x = 0; x < dw; ++x) {
            const Span columns = Covered(x, dw, sw);
            const std::uint32_t count = (rows.end - rows.first) * (columns.end - columns.first);
            for (std::uint32_t c = 0; c < 4; ++c) {
                std::uint32_t sum = 0;
                for (std::uint32_t sy = rows.first; sy < rows.end; ++sy) {
                    for (std::uint32_t sx = columns.first; sx < columns.end; ++sx) {
                        sum += source[(std::size_t{sy} * sw + sx) * 4 + c];
                    }
                }
                out[(std::size_t{y} * dw + x) * 4 + c] = static_cast<std::uint16_t>((sum + count / 2) / count);
            }
        }
    }
    return out;
}

// A normal map's next level from its last one, in bytes: each component as 2 * byte - 255, summed over the box (the
// direction of the average), made unit length, back to bytes; alpha averaged.
std::vector<std::uint8_t> DownsampleNormals(const std::vector<std::uint8_t>& source, const std::uint32_t sw,
                                            const std::uint32_t sh, const std::uint32_t dw, const std::uint32_t dh) {
    std::vector<std::uint8_t> out(std::size_t{dw} * dh * 4);
    for (std::uint32_t y = 0; y < dh; ++y) {
        const Span rows = Covered(y, dh, sh);
        for (std::uint32_t x = 0; x < dw; ++x) {
            const Span columns = Covered(x, dw, sw);
            const std::uint32_t count = (rows.end - rows.first) * (columns.end - columns.first);
            std::array<std::int64_t, 3> sum{0, 0, 0};
            std::uint32_t alpha = 0;
            for (std::uint32_t sy = rows.first; sy < rows.end; ++sy) {
                for (std::uint32_t sx = columns.first; sx < columns.end; ++sx) {
                    const std::uint8_t* p = source.data() + (std::size_t{sy} * sw + sx) * 4;
                    for (std::size_t c = 0; c < 3; ++c) sum[c] += 2 * std::int64_t{p[c]} - 255;
                    alpha += p[3];
                }
            }
            std::uint8_t* q = out.data() + (std::size_t{y} * dw + x) * 4;
            const std::int64_t squared = sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2];
            if (squared == 0) {
                // No direction to keep: straight out of the surface.
                q[0] = 128;
                q[1] = 128;
                q[2] = 255;
            } else {
                // An integer below 2^53 converts exactly; sqrt and the division are correctly rounded (IEEE 754), and
                // each step is its own statement so no compiler fuses them.
                const double length = std::sqrt(static_cast<double>(squared));
                for (std::size_t c = 0; c < 3; ++c) {
                    const double unit = static_cast<double>(sum[c]) / length;
                    const double shifted = unit + 1.0;
                    const double scaled = shifted * 127.5;
                    const double rounded = std::floor(scaled + 0.5);
                    q[c] = static_cast<std::uint8_t>(std::clamp(rounded, 0.0, 255.0));
                }
            }
            q[3] = static_cast<std::uint8_t>((alpha + count / 2) / count);
        }
    }
    return out;
}

} // namespace

ImageData GenerateMips(const ImageData& image, const MipOptions options) {
    GYO_ASSERT(image.Format() == ImageFormat::Rgba8 && image.LevelCount() == 1);
    GYO_ASSERT(!options.normalMap || image.GetColorSpace() == ColorSpace::Linear);
    const std::uint32_t width = image.Width();
    const std::uint32_t height = image.Height();
    const std::uint32_t levels = FullMipCount(width, height);
    const std::span<const std::uint8_t> base = image.Pixels();
    std::vector<std::uint8_t> bytes(base.begin(), base.end());
    bytes.reserve(bytes.size() * 4 / 3 + 4 * levels);

    if (options.normalMap) {
        std::vector<std::uint8_t> last(base.begin(), base.end());
        for (std::uint32_t i = 1; i < levels; ++i) {
            last = DownsampleNormals(last, LevelExtent(width, i - 1), LevelExtent(height, i - 1), LevelExtent(width, i),
                                     LevelExtent(height, i));
            bytes.insert(bytes.end(), last.begin(), last.end());
        }
        return ImageData(width, height, image.GetColorSpace(), ImageFormat::Rgba8, levels, std::move(bytes));
    }

    const bool srgb = image.GetColorSpace() == ColorSpace::Srgb;
    Level16 last(base.size());
    for (std::size_t i = 0; i < base.size(); ++i) {
        const bool colour = srgb && i % 4 != 3;
        last[i] = colour ? kSrgbToLinear16[base[i]] : static_cast<std::uint16_t>(base[i] * 257u);
    }
    for (std::uint32_t i = 1; i < levels; ++i) {
        last = Downsample(last, LevelExtent(width, i - 1), LevelExtent(height, i - 1), LevelExtent(width, i),
                          LevelExtent(height, i));
        for (std::size_t k = 0; k < last.size(); ++k) {
            const bool colour = srgb && k % 4 != 3;
            bytes.push_back(colour ? EncodeSrgb(last[k]) : EncodeLinear(last[k]));
        }
    }
    return ImageData(width, height, image.GetColorSpace(), ImageFormat::Rgba8, levels, std::move(bytes));
}

} // namespace GYO::Engine::Image
