#pragma once

#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <string>

namespace f2o::test {

struct FixtureMedia {
    std::filesystem::path dir;
    std::filesystem::path mp4_video;
    std::filesystem::path mkv_video;
    std::filesystem::path long_mp4;
    std::filesystem::path wav_audio;
};

inline const FixtureMedia& ensure_fixtures() {
    static FixtureMedia fixtures;
    static std::once_flag once;
    std::call_once(once, []() {
        fixtures.dir = std::filesystem::temp_directory_path() / "f2o_gtest_fixtures";
        std::filesystem::create_directories(fixtures.dir);

        fixtures.mp4_video = fixtures.dir / "sample_h264_aac.mp4";
        fixtures.mkv_video = fixtures.dir / "sample_h264_aac.mkv";
        fixtures.long_mp4 = fixtures.dir / "sample_long.mp4";
        fixtures.wav_audio = fixtures.dir / "sample_audio.wav";

        auto run_cmd = [](const std::string& cmd) {
            int rc = std::system(cmd.c_str());
            if (rc != 0) {
                throw std::runtime_error("Fixture generation command failed: " + cmd);
            }
        };

        if (!std::filesystem::exists(fixtures.mp4_video)) {
            run_cmd("ffmpeg -y -v error "
                    "-f lavfi -i testsrc2=duration=4:size=640x360:rate=25 "
                    "-f lavfi -i sine=frequency=440:sample_rate=44100:duration=4 "
                    "-c:v libx264 -preset ultrafast -pix_fmt yuv420p "
                    "-c:a aac -b:a 128k -ac 2 "
                    "-metadata title=\"Sample Video\" "
                    "-metadata artist=\"Format2Others Lab\" "
                    "-metadata album=\"Test Suite\" "
                    "\"" +
                    fixtures.mp4_video.string() + "\"");
        }

        if (!std::filesystem::exists(fixtures.mkv_video)) {
            run_cmd("ffmpeg -y -v error -i \"" + fixtures.mp4_video.string() +
                    "\" -c copy \"" + fixtures.mkv_video.string() + "\"");
        }

        if (!std::filesystem::exists(fixtures.long_mp4)) {
            run_cmd("ffmpeg -y -v error "
                    "-f lavfi -i testsrc2=duration=6:size=640x360:rate=25 "
                    "-f lavfi -i sine=frequency=520:sample_rate=48000:duration=6 "
                    "-c:v libx264 -preset ultrafast -pix_fmt yuv420p -b:v 1800k "
                    "-c:a aac -b:a 128k -ac 2 \"" +
                    fixtures.long_mp4.string() + "\"");
        }

        if (!std::filesystem::exists(fixtures.wav_audio)) {
            run_cmd("ffmpeg -y -v error "
                    "-f lavfi -i sine=frequency=660:sample_rate=48000:duration=3 "
                    "-ac 2 -c:a pcm_s16le \"" +
                    fixtures.wav_audio.string() + "\"");
        }
    });
    return fixtures;
}

inline std::filesystem::path test_output_dir(const std::string& suite_name) {
    auto dir = std::filesystem::temp_directory_path() / "f2o_gtest_out" / suite_name;
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace f2o::test
