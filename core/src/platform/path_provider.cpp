#include "f2o/platform/path_provider.hpp"

#include <atomic>
#include <cstdlib>

namespace f2o {

std::filesystem::path PathProvider::default_output_directory() {
#if defined(_WIN32)
    if (const char* profile = std::getenv("USERPROFILE")) {
        return std::filesystem::path(profile) / "Videos" / "Format2Others";
    }
#elif defined(__ANDROID__) || defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "Documents" / "Format2Others";
    }
#else
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "Format2Others_Output";
    }
#endif
    return std::filesystem::current_path() / "Format2Others_Output";
}

std::filesystem::path PathProvider::temp_directory() {
    std::error_code ec;
    auto dir = std::filesystem::temp_directory_path(ec) / "format2others";
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::filesystem::path PathProvider::make_output_path(const std::filesystem::path& input_path,
                                                     const std::filesystem::path& output_dir,
                                                     const std::string& target_container,
                                                     const std::string& suffix) {
    const std::filesystem::path base_dir =
        output_dir.empty() ? input_path.parent_path() : output_dir;
    const std::string stem = input_path.stem().string() + suffix;
    const std::string ext =
        (!target_container.empty() && target_container[0] == '.') ? target_container
                                                                  : ("." + target_container);

    std::filesystem::path candidate = base_dir / (stem + ext);
    std::error_code ec;
    int counter = 1;
    while (std::filesystem::exists(candidate, ec) ||
           std::filesystem::equivalent(candidate, input_path, ec)) {
        ec.clear();
        candidate = base_dir / (stem + "_" + std::to_string(counter++) + ext);
    }
    return candidate;
}

std::filesystem::path PathProvider::make_staging_path(
    const std::filesystem::path& final_output_path) {
    static std::atomic<std::uint64_t> seq{0};
    const auto id = ++seq;
    const auto parent = final_output_path.parent_path();
    const auto stem = final_output_path.stem().string();
    const auto ext = final_output_path.extension().string();
    return parent / ("." + stem + ".f2o_tmp_" + std::to_string(id) + ext);
}

}  // namespace f2o
