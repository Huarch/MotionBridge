#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace motion_bridge {

struct ReleaseVersion {
    unsigned int major{};
    unsigned int minor{};
    unsigned int patch{};

    auto operator<=>(const ReleaseVersion&) const = default;
};

// Accept stable GitHub-style tags such as v0.1.7 or 0.1.7. Pre-release and
// malformed tags intentionally do not compare as installable updates.
[[nodiscard]] std::optional<ReleaseVersion> parse_release_version(std::string_view text);

// Extract the tag name from a GitHub latest-release redirect URL such as
// "https://github.com/Huarch/MotionBridge/releases/tag/v2.2.0" or its
// repository-relative path "/Huarch/MotionBridge/releases/tag/v2.2.0".
[[nodiscard]] std::optional<std::string> extract_release_tag_from_redirect_url(
    std::string_view location,
    std::string_view expected_repo_path = "/Huarch/MotionBridge");

} // namespace motion_bridge
