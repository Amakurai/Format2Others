#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "f2o/engine/task_scheduler.hpp"
#include "f2o/media/cover_extractor.hpp"
#include "f2o/model/presets.hpp"
#include "f2o/planner/smart_planner.hpp"
#include "f2o/probe/media_prober.hpp"

using json = nlohmann::json;

namespace {

void print_usage() {
    std::cout << "Format2Others CLI (C++20 / FFmpeg C API)\n\n"
              << "Usage:\n"
              << "  f2o-cli capabilities\n"
              << "  f2o-cli presets\n"
              << "  f2o-cli probe <input_file>\n"
              << "  f2o-cli thumb <video_file> -t <sec> -o <cover.jpg>\n"
              << "  f2o-cli convert <input_file> -o <output_file> [options]\n\n"
              << "Convert options:\n"
              << "  --mode <video2video|audio2audio|video2audio>\n"
              << "  --preset <preset_id>\n"
              << "  --format <mp4|mkv|mov|webm|m4a|mp3|flac|ogg|opus|wav>\n"
              << "  --vcodec <auto|libx264|libx265|libvpx-vp9|...>\n"
              << "  --acodec <auto|aac|libmp3lame|flac|libopus|libvorbis|pcm_s16le>\n"
              << "  --no-remux                  Force re-encoding (disable Smart Remux)\n"
              << "  --width <px>  --height <px> --fps <val>\n"
              << "  --crf <0..51> --vbitrate <kbps> --abitrate <kbps>\n"
              << "  --target-size-mb <MB> [--no-twopass]\n"
              << "  --sample-rate <Hz> --channels <1|2> --loudnorm\n"
              << "  --start <sec> --end <sec> --mute\n"
              << "  --title <str> --artist <str> --album <str> --date <str>\n"
              << "  --cover-mode <keep|frame|file|none> --cover-time <sec> --cover-file <img_path>\n";
}

json media_to_json(const f2o::MediaInfo& m) {
    json j;
    j["path"] = m.path.string();
    j["file_size_bytes"] = m.file_size_bytes;
    j["container_format"] = m.container_format;
    j["duration_sec"] = m.duration_sec;
    j["overall_bitrate_bps"] = m.overall_bitrate_bps;
    j["has_attached_cover"] = m.has_attached_cover;
    j["metadata"] = m.metadata;
    if (m.video) {
        j["video"] = {
            {"codec", m.video->codec_name},
            {"width", m.video->width},
            {"height", m.video->height},
            {"fps", m.video->fps},
            {"bitrate_bps", m.video->bitrate_bps},
            {"pixel_format", m.video->pixel_format},
        };
    }
    if (m.audio) {
        j["audio"] = {
            {"codec", m.audio->codec_name},
            {"sample_rate", m.audio->sample_rate},
            {"channels", m.audio->channels},
            {"channel_layout", m.audio->channel_layout},
            {"bitrate_bps", m.audio->bitrate_bps},
            {"sample_format", m.audio->sample_format},
        };
    }
    return j;
}

int cmd_capabilities() {
    const auto& caps = f2o::CodecCapabilityDetector::detect();
    json j;
    j["video_encoders"] = json::array();
    for (const auto& c : caps.video_encoders) {
        j["video_encoders"].push_back(
            {{"name", c.name}, {"family", c.codec_family}, {"hardware", c.is_hardware}, {"desc", c.description}});
    }
    j["audio_encoders"] = json::array();
    for (const auto& c : caps.audio_encoders) {
        j["audio_encoders"].push_back(
            {{"name", c.name}, {"family", c.codec_family}, {"desc", c.description}});
    }
    std::cout << j.dump(2) << "\n";
    return 0;
}

int cmd_presets() {
    json arr = json::array();
    for (const auto& p : f2o::PresetRegistry::all()) {
        arr.push_back({{"id", p.id},
                       {"name", p.name},
                       {"mode", f2o::to_string(p.options.mode)},
                       {"container", p.options.target_container},
                       {"badge", p.badge},
                       {"description", p.description}});
    }
    std::cout << arr.dump(2) << "\n";
    return 0;
}

int cmd_probe(const std::filesystem::path& path) {
    auto res = f2o::MediaProber::probe(path);
    if (!res) {
        std::cerr << "Error: " << res.error().format() << "\n";
        return 1;
    }
    std::cout << media_to_json(res.value()).dump(2) << "\n";
    return 0;
}

int cmd_thumb(int argc, char** argv) {
    if (argc < 3) {
        print_usage();
        return 1;
    }
    std::filesystem::path video_path = argv[2];
    std::filesystem::path out_path = "cover.jpg";
    double ts = 0.0;
    for (int i = 3; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "-t" || arg == "--time") && i + 1 < argc) {
            ts = std::stod(argv[++i]);
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_path = argv[++i];
        }
    }
    auto res = f2o::CoverExtractor::extract_video_frame(video_path, ts, 800);
    if (!res) {
        std::cerr << "Error: " << res.error().format() << "\n";
        return 1;
    }
    std::ofstream ofs(out_path, std::ios::binary);
    ofs.write(reinterpret_cast<const char*>(res.value().data.data()),
              static_cast<std::streamsize>(res.value().data.size()));
    std::cout << "Extracted thumbnail (" << res.value().width << "x" << res.value().height << ", "
              << res.value().data.size() << " bytes) -> " << out_path << "\n";
    return 0;
}

int cmd_convert(int argc, char** argv) {
    if (argc < 3) {
        print_usage();
        return 1;
    }
    std::filesystem::path input_path = argv[2];
    std::filesystem::path output_path;
    f2o::TranscodeOptions opts;
    bool container_explicit = false;

    for (int i = 3; i < argc; ++i) {
        std::string arg = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) {
                throw std::runtime_error("Missing value for option: " + arg);
            }
            return argv[++i];
        };

        if (arg == "-o" || arg == "--output") {
            output_path = next();
        } else if (arg == "--preset") {
            auto p = f2o::PresetRegistry::find_by_id(next());
            if (!p) {
                std::cerr << "Unknown preset\n";
                return 1;
            }
            opts = p->options;
        } else if (arg == "--mode") {
            const auto m = next();
            if (m == "video2video") opts.mode = f2o::ConvertMode::VideoToVideo;
            else if (m == "audio2audio") opts.mode = f2o::ConvertMode::AudioToAudio;
            else if (m == "video2audio") opts.mode = f2o::ConvertMode::VideoToAudio;
        } else if (arg == "--format") {
            opts.target_container = next();
            container_explicit = true;
        } else if (arg == "--vcodec") {
            opts.video_encoder = next();
        } else if (arg == "--acodec") {
            opts.audio_encoder = next();
        } else if (arg == "--no-remux") {
            opts.smart_remux = false;
        } else if (arg == "--width") {
            opts.width = std::stoi(next());
        } else if (arg == "--height") {
            opts.height = std::stoi(next());
        } else if (arg == "--fps") {
            opts.fps = std::stod(next());
        } else if (arg == "--crf") {
            opts.quality_mode = f2o::QualityControlMode::Crf;
            opts.crf = std::stoi(next());
        } else if (arg == "--vbitrate") {
            opts.quality_mode = f2o::QualityControlMode::TargetBitrate;
            opts.video_bitrate_bps = std::stoll(next()) * 1000;
        } else if (arg == "--abitrate") {
            opts.audio_bitrate_bps = std::stoll(next()) * 1000;
        } else if (arg == "--target-size-mb") {
            opts.quality_mode = f2o::QualityControlMode::TargetFileSize;
            opts.target_size_bytes =
                static_cast<std::uint64_t>(std::stod(next()) * 1024.0 * 1024.0);
        } else if (arg == "--no-twopass") {
            opts.two_pass = false;
        } else if (arg == "--sample-rate") {
            opts.sample_rate = std::stoi(next());
        } else if (arg == "--channels") {
            opts.channels = std::stoi(next());
        } else if (arg == "--loudnorm") {
            opts.normalize_loudness = true;
        } else if (arg == "--start") {
            opts.start_sec = std::stod(next());
        } else if (arg == "--end") {
            opts.end_sec = std::stod(next());
        } else if (arg == "--mute") {
            opts.strip_audio = true;
        } else if (arg == "--title") {
            opts.metadata_overrides["title"] = next();
        } else if (arg == "--artist") {
            opts.metadata_overrides["artist"] = next();
        } else if (arg == "--album") {
            opts.metadata_overrides["album"] = next();
        } else if (arg == "--date") {
            opts.metadata_overrides["date"] = next();
        } else if (arg == "--cover-mode") {
            const auto cm = next();
            if (cm == "keep") opts.cover_mode = f2o::CoverMode::KeepOriginal;
            else if (cm == "frame") opts.cover_mode = f2o::CoverMode::ExtractVideoFrame;
            else if (cm == "file") opts.cover_mode = f2o::CoverMode::ExternalImage;
            else if (cm == "none") opts.cover_mode = f2o::CoverMode::None;
        } else if (arg == "--cover-time") {
            opts.cover_mode = f2o::CoverMode::ExtractVideoFrame;
            opts.cover_frame_time_sec = std::stod(next());
        } else if (arg == "--cover-file") {
            opts.cover_mode = f2o::CoverMode::ExternalImage;
            opts.external_cover_path = next();
        }
    }

    if (output_path.empty()) {
        std::cerr << "Error: -o <output_file> is required\n";
        return 1;
    }
    if (!container_explicit && output_path.has_extension()) {
        opts.target_container = f2o::SmartPlanner::normalize_container(output_path.extension().string());
    }

    auto probe_res = f2o::MediaProber::probe(input_path);
    if (!probe_res) {
        std::cerr << "Probe failed: " << probe_res.error().format() << "\n";
        return 1;
    }
    auto plan_res = f2o::SmartPlanner::plan(probe_res.value(), opts,
                                            f2o::CodecCapabilityDetector::detect());
    if (!plan_res) {
        std::cerr << "Plan failed: " << plan_res.error().format() << "\n";
        return 1;
    }
    std::cout << "Plan: " << plan_res.value().summary << "\n";
    for (const auto& w : plan_res.value().warnings) {
        std::cout << "  [Warn] " << w << "\n";
    }

    auto res = f2o::ConverterEngine::convert_sync(
        input_path, output_path, opts, {},
        [](const f2o::ProgressInfo& p) {
            std::cout << "\r  Progress: " << std::fixed << std::setprecision(1) << p.percent
                      << "% | Speed: " << p.speed_x << "x | Pass " << p.current_pass << "/"
                      << p.total_passes << "   " << std::flush;
        },
        &probe_res.value());

    std::cout << "\n";
    if (!res) {
        std::cerr << "Conversion failed: " << res.error().format() << "\n";
        return 1;
    }

    const auto& s = res.value();
    std::cout << "Done! " << s.output_path << " (" << s.output_bytes << " bytes, " << std::fixed
              << std::setprecision(2) << s.elapsed_sec << "s, "
              << (s.was_remux ? "Smart Remux" : "Transcode") << ")\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }
    try {
        const std::string cmd = argv[1];
        if (cmd == "capabilities") return cmd_capabilities();
        if (cmd == "presets") return cmd_presets();
        if (cmd == "probe" && argc >= 3) return cmd_probe(argv[2]);
        if (cmd == "thumb") return cmd_thumb(argc, argv);
        if (cmd == "convert") return cmd_convert(argc, argv);
        print_usage();
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "Exception: " << ex.what() << "\n";
        return 1;
    }
}
