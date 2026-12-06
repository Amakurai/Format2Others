#pragma once

#include <filesystem>
#include <string>

namespace f2o {

/// Cross-platform path & naming abstraction.
/// On desktop platforms uses std::filesystem directly; designed with clean
/// extension points for Android SAF / iOS app sandbox URI staging.
class PathProvider {
public:
    [[nodiscard]] static std::filesystem::path default_output_directory();
    [[nodiscard]] static std::filesystem::path temp_directory();

    /// Build a collision-free output file path with the desired target container extension.
    [[nodiscard]] static std::filesystem::path make_output_path(
        const std::filesystem::path& input_path,
        const std::filesystem::path& output_dir,
        const std::string& target_container,
        const std::string& suffix = "");

    /// Create a temporary sibling path preserving the container extension so FFmpeg
    /// can auto-detect the muxer format while guaranteeing atomic rename on completion.
    [[nodiscard]] static std::filesystem::path make_staging_path(
        const std::filesystem::path& final_output_path);
};

}  // namespace f2o
