#include "engine/default_fonts/DefaultFonts.hpp"

#include <array>

#include "EmbeddedFontBytes.hpp"

namespace GYO::Engine::DefaultFonts {

std::span<const EmbeddedFont> Fonts() noexcept {
    static const std::array<EmbeddedFont, 2> fonts{{
        {"BIZUDPGothic-Regular", Detail::BizUdpGothicRegular()},
        {"NotoSansTC-Regular", Detail::NotoSansTcRegular()},
    }};
    return fonts;
}

} // namespace GYO::Engine::DefaultFonts
