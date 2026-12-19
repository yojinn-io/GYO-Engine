#include "object_fps_pvp/match/AdmissionRefusal.hpp"

#include <charconv>
#include <system_error>

namespace object_fps_pvp::match {

namespace {

constexpr std::string_view kCodeOpen = "[refusal ";
constexpr char kCodeClose = ']';
constexpr auto kFirstRefusal = static_cast<unsigned>(AdmissionRefusal::Length);
constexpr auto kLastRefusal = static_cast<unsigned>(AdmissionRefusal::MatchFull);

} // namespace

std::string_view AdmissionRefusalName(const AdmissionRefusal refusal) noexcept {
    switch (refusal) {
    case AdmissionRefusal::Length: return "token length";
    case AdmissionRefusal::Version: return "token version";
    case AdmissionRefusal::Signature: return "token signature";
    case AdmissionRefusal::Match: return "token match";
    case AdmissionRefusal::User: return "token user";
    case AdmissionRefusal::Expired: return "token expired";
    case AdmissionRefusal::LeftMatch: return "left the match";
    case AdmissionRefusal::MatchFull: return "the match is full";
    }
    return "refused";
}

std::string EncodeAdmissionRefusal(const AdmissionRefusal refusal) {
    std::string detail(kCodeOpen);
    detail += std::to_string(static_cast<unsigned>(refusal));
    detail += kCodeClose;
    detail += ' ';
    detail += AdmissionRefusalName(refusal);
    return detail;
}

std::optional<AdmissionRefusal> DecodeAdmissionRefusal(std::string_view detail) noexcept {
    if (!detail.starts_with(kCodeOpen)) return std::nullopt;
    detail.remove_prefix(kCodeOpen.size());
    const std::size_t close = detail.find(kCodeClose);
    if (close == std::string_view::npos) return std::nullopt;
    unsigned value = 0;
    const char* const end = detail.data() + close;
    const auto [stopped, failure] = std::from_chars(detail.data(), end, value);
    if (failure != std::errc{} || stopped != end) return std::nullopt;
    if (value < kFirstRefusal || value > kLastRefusal) return std::nullopt;
    return static_cast<AdmissionRefusal>(value);
}

} // namespace object_fps_pvp::match
