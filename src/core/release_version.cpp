#include "motion_bridge/release_version.hpp"

#include <array>
#include <charconv>
#include <string>

namespace motion_bridge {

std::optional<ReleaseVersion> parse_release_version(std::string_view text) {
    if (text.starts_with('v') || text.starts_with('V')) text.remove_prefix(1);

    std::array<unsigned int, 3> parts{};
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const auto separator = text.find('.');
        const auto token = text.substr(0, separator);
        if (token.empty()) return std::nullopt;

        const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), parts[index]);
        if (error != std::errc{} || end != token.data() + token.size()) return std::nullopt;

        if (index + 1 == parts.size()) {
            if (separator != std::string_view::npos) return std::nullopt;
        } else {
            if (separator == std::string_view::npos) return std::nullopt;
            text.remove_prefix(separator + 1);
        }
    }
    return ReleaseVersion{parts[0], parts[1], parts[2]};
}

std::optional<std::string> extract_release_tag_from_redirect_url(
    std::string_view location,
    const std::string_view expected_repo_path) {
    constexpr std::string_view kGithubOrigin = "https://github.com";
    if (location.starts_with(kGithubOrigin)) {
        location.remove_prefix(kGithubOrigin.size());
    } else if (!location.starts_with('/')) {
        return std::nullopt;
    }

    const std::string expected_prefix = std::string(expected_repo_path) + "/releases/tag/";
    if (!location.starts_with(expected_prefix)) return std::nullopt;
    location.remove_prefix(expected_prefix.size());

    const auto stop = location.find_first_of("/?#");
    const auto tag = location.substr(0, stop);
    if (tag.empty()) return std::nullopt;
    return std::string(tag);
}

} // namespace motion_bridge
