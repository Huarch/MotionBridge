#include "motion_bridge/release_version.hpp"

#include <cstdlib>
#include <iostream>

using motion_bridge::ReleaseVersion;
using motion_bridge::extract_release_tag_from_redirect_url;
using motion_bridge::parse_release_version;

int main() {
    if (parse_release_version("v0.1.7") != ReleaseVersion{0, 1, 7} ||
        parse_release_version("1.10.0") != ReleaseVersion{1, 10, 0} ||
        parse_release_version("v1.2") ||
        parse_release_version("v1.2.3-beta") ||
        parse_release_version("release-1.2.3")) {
        std::cerr << "Release version parsing failed\n";
        return EXIT_FAILURE;
    }
    if (!(ReleaseVersion{0, 1, 8} > ReleaseVersion{0, 1, 7}) ||
        !(ReleaseVersion{1, 0, 0} > ReleaseVersion{0, 99, 99}) ||
        !(ReleaseVersion{0, 1, 7} == ReleaseVersion{0, 1, 7})) {
        std::cerr << "Release version comparison failed\n";
        return EXIT_FAILURE;
    }
    if (extract_release_tag_from_redirect_url("https://github.com/Huarch/MotionBridge/releases/tag/v2.2.0") != "v2.2.0" ||
        extract_release_tag_from_redirect_url("/Huarch/MotionBridge/releases/tag/v2.3.1?foo=1#top") != "v2.3.1" ||
        extract_release_tag_from_redirect_url("https://github.com/Huarch/MotionBridge/releases") ||
        extract_release_tag_from_redirect_url("https://evil.example/Huarch/MotionBridge/releases/tag/v9.9.9") ||
        extract_release_tag_from_redirect_url("https://github.com/Other/Repo/releases/tag/v2.2.0")) {
        std::cerr << "Redirect tag extraction failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "Release version tests passed\n";
    return EXIT_SUCCESS;
}
