#include "f2o/planner/smart_planner.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>

extern "C" {
#include <libavcodec/avcodec.h>
}

namespace f2o {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string muxer_name_for_container(const std::string& container) {
    if (container == "mp4") return "mp4";
    if (container == "m4a") return "ipod";
    if (container == "mkv") return "matroska";
    if (container == "mov") return "mov";
    if (container == "webm") return "webm";
    if (container == "avi") return "avi";
    if (container == "mp3") return "mp3";
    if (container == "flac") return "flac";
    if (container == "ogg") return "ogg";
    if (container == "opus") return "opus";
    if (container == "wav") return "wav";
    return "";
}

bool is_audio_only_container(const std::string& container) {
    return container == "m4a" || container == "mp3" || container == "flac" ||
           container == "ogg" || container == "opus" || container == "wav";
}

std::string encoder_family(const std::string& encoder_name) {
    const auto e = to_lower(encoder_name);
    if (e.find("264") != std::string::npos || e == "h264") return "h264";
    if (e.find("265") != std::string::npos || e.find("hevc") != std::string::npos) return "hevc";
    if (e.find("vp9") != std::string::npos) return "vp9";
    if (e.find("vp8") != std::string::npos || e == "libvpx") return "vp8";
    if (e.find("av1") != std::string::npos) return "av1";
    if (e.find("mpeg4") != std::string::npos) return "mpeg4";
    if (e.find("aac") != std::string::npos) return "aac";
    if (e.find("mp3") != std::string::npos) return "mp3";
    if (e.find("flac") != std::string::npos) return "flac";
    if (e.find("opus") != std::string::npos) return "opus";
    if (e.find("vorbis") != std::string::npos) return "vorbis";
    if (e.find("alac") != std::string::npos) return "alac";
    if (e.find("pcm") != std::string::npos) return "pcm_s16le";
    return e;
}

std::string resolve_video_encoder(const std::string& container,
                                  const std::string& requested,
                                  bool prefer_hw,
                                  const SystemCapabilities& caps,
                                  bool& used_hw) {
    used_hw = false;
    auto pick_first = [&](const std::vector<std::string>& names) -> std::string {
        for (const auto& name : names) {
            for (const auto& c : caps.video_encoders) {
                if (c.name == name) {
                    used_hw = c.is_hardware;
                    return c.name;
                }
            }
        }
        return "";
    };

    if (!requested.empty() && requested != "auto") {
        if (caps.has_encoder(requested)) {
            for (const auto& c : caps.video_encoders) {
                if (c.name == requested) {
                    used_hw = c.is_hardware;
                    break;
                }
            }
            return requested;
        }
    }

    if (container == "webm") {
        if (auto e = pick_first({"libvpx-vp9", "libvpx", "libsvtav1"}); !e.empty()) {
            return e;
        }
    }

    if (prefer_hw) {
        if (auto hw = pick_first({"h264_nvenc", "h264_videotoolbox", "h264_qsv", "h264_vaapi"});
            !hw.empty()) {
            return hw;
        }
    }

    return pick_first({"libx264", "libx265", "mpeg4", "libvpx-vp9", "libvpx"});
}

std::string resolve_audio_encoder(const std::string& container,
                                  const std::string& requested,
                                  const SystemCapabilities& caps) {
    auto pick_first = [&](const std::vector<std::string>& names) -> std::string {
        for (const auto& name : names) {
            if (caps.has_encoder(name)) {
                return name;
            }
        }
        return "";
    };

    if (!requested.empty() && requested != "auto") {
        if (caps.has_encoder(requested)) {
            return requested;
        }
    }

    if (container == "mp3") return pick_first({"libmp3lame"});
    if (container == "flac") return pick_first({"flac"});
    if (container == "wav") return pick_first({"pcm_s16le"});
    if (container == "opus") return pick_first({"libopus"});
    if (container == "ogg") return pick_first({"libvorbis", "libopus", "flac"});
    if (container == "webm") return pick_first({"libopus", "libvorbis"});
    if (container == "m4a" || container == "mp4" || container == "mov") {
        return pick_first({"aac", "alac", "libmp3lame"});
    }
    if (container == "avi") return pick_first({"libmp3lame", "pcm_s16le"});
    return pick_first({"aac", "libopus", "libmp3lame", "flac", "pcm_s16le"});
}

bool is_lossless_audio_encoder(const std::string& enc) {
    return enc == "flac" || enc == "pcm_s16le" || enc == "alac";
}

bool encoder_supports_in_memory_twopass(const std::string& enc) {
    return enc == "libx264" || enc == "mpeg4" || enc == "libvpx-vp9" || enc == "libvpx";
}

std::string format_mb(double bytes) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0)) << " MB";
    return oss.str();
}

}  // namespace

std::string SmartPlanner::normalize_container(const std::string& container) {
    std::string c = to_lower(container);
    while (!c.empty() && c.front() == '.') {
        c.erase(c.begin());
    }
    if (c == "matroska") return "mkv";
    if (c == "ipod") return "m4a";
    return c;
}

bool SmartPlanner::is_video_codec_compatible(const std::string& raw_container, int codec_id) {
    const auto container = normalize_container(raw_container);
    const auto id = static_cast<AVCodecID>(codec_id);
    if (container == "mp4") {
        return id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_HEVC || id == AV_CODEC_ID_AV1 ||
               id == AV_CODEC_ID_MPEG4;
    }
    if (container == "mov") {
        return id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_HEVC || id == AV_CODEC_ID_MPEG4 ||
               id == AV_CODEC_ID_PRORES;
    }
    if (container == "mkv") {
        return id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_HEVC || id == AV_CODEC_ID_VP8 ||
               id == AV_CODEC_ID_VP9 || id == AV_CODEC_ID_AV1 || id == AV_CODEC_ID_MPEG4;
    }
    if (container == "webm") {
        return id == AV_CODEC_ID_VP8 || id == AV_CODEC_ID_VP9 || id == AV_CODEC_ID_AV1;
    }
    if (container == "avi") {
        return id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_MPEG4 || id == AV_CODEC_ID_MJPEG;
    }
    return false;
}

bool SmartPlanner::is_audio_codec_compatible(const std::string& raw_container, int codec_id) {
    const auto container = normalize_container(raw_container);
    const auto id = static_cast<AVCodecID>(codec_id);
    if (container == "mp4") {
        return id == AV_CODEC_ID_AAC || id == AV_CODEC_ID_MP3 || id == AV_CODEC_ID_ALAC ||
               id == AV_CODEC_ID_OPUS || id == AV_CODEC_ID_AC3;
    }
    if (container == "m4a") {
        return id == AV_CODEC_ID_AAC || id == AV_CODEC_ID_ALAC;
    }
    if (container == "mov") {
        return id == AV_CODEC_ID_AAC || id == AV_CODEC_ID_MP3 || id == AV_CODEC_ID_ALAC ||
               id == AV_CODEC_ID_PCM_S16LE || id == AV_CODEC_ID_PCM_S24LE ||
               id == AV_CODEC_ID_AC3;
    }
    if (container == "mkv") {
        return id == AV_CODEC_ID_AAC || id == AV_CODEC_ID_MP3 || id == AV_CODEC_ID_FLAC ||
               id == AV_CODEC_ID_OPUS || id == AV_CODEC_ID_VORBIS || id == AV_CODEC_ID_ALAC ||
               id == AV_CODEC_ID_AC3 || id == AV_CODEC_ID_PCM_S16LE ||
               id == AV_CODEC_ID_PCM_S24LE;
    }
    if (container == "webm") {
        return id == AV_CODEC_ID_OPUS || id == AV_CODEC_ID_VORBIS;
    }
    if (container == "avi") {
        return id == AV_CODEC_ID_MP3 || id == AV_CODEC_ID_PCM_S16LE || id == AV_CODEC_ID_AC3;
    }
    if (container == "mp3") {
        return id == AV_CODEC_ID_MP3;
    }
    if (container == "flac") {
        return id == AV_CODEC_ID_FLAC;
    }
    if (container == "ogg") {
        return id == AV_CODEC_ID_VORBIS || id == AV_CODEC_ID_OPUS || id == AV_CODEC_ID_FLAC;
    }
    if (container == "opus") {
        return id == AV_CODEC_ID_OPUS;
    }
    if (container == "wav") {
        return id == AV_CODEC_ID_PCM_S16LE || id == AV_CODEC_ID_PCM_S24LE ||
               id == AV_CODEC_ID_PCM_F32LE;
    }
    return false;
}

bool SmartPlanner::container_supports_cover(const std::string& raw_container) {
    const auto c = normalize_container(raw_container);
    return c == "mp3" || c == "m4a" || c == "mp4" || c == "mov" || c == "flac";
}

Result<ExecutionPlan> SmartPlanner::plan(const MediaInfo& media,
                                         const TranscodeOptions& options,
                                         const SystemCapabilities& caps) {
    ExecutionPlan plan;
    plan.target_container = normalize_container(options.target_container);
    plan.muxer_format_name = muxer_name_for_container(plan.target_container);
    if (plan.muxer_format_name.empty()) {
        return Result<ExecutionPlan>::fail(
            ErrorCode::UnsupportedFormat,
            "Unsupported target container: '" + options.target_container + "'");
    }

    // Validate trim range
    const double src_dur = std::max(0.0, media.duration_sec);
    plan.effective_start_sec = options.start_sec.value_or(0.0);
    if (plan.effective_start_sec < 0.0) {
        return Result<ExecutionPlan>::fail(ErrorCode::InvalidArgument,
                                           "Trim start time cannot be negative");
    }
    plan.effective_end_sec =
        options.end_sec.has_value() ? std::min(*options.end_sec, src_dur > 0.0 ? src_dur : *options.end_sec)
                                    : src_dur;
    if (options.end_sec.has_value() && *options.end_sec <= plan.effective_start_sec) {
        return Result<ExecutionPlan>::fail(ErrorCode::InvalidArgument,
                                           "Trim end time must be greater than start time");
    }
    if (src_dur > 0.0 && plan.effective_start_sec >= src_dur) {
        return Result<ExecutionPlan>::fail(ErrorCode::InvalidArgument,
                                           "Trim start time exceeds media duration");
    }
    plan.effective_duration_sec =
        std::max(0.0, plan.effective_end_sec - plan.effective_start_sec);

    const bool audio_only_target =
        options.mode != ConvertMode::VideoToVideo || is_audio_only_container(plan.target_container);

    // Determine video stream action
    if (!audio_only_target && media.has_video()) {
        const bool needs_video_filter = options.width > 0 || options.height > 0 || options.fps > 0.0;
        const bool needs_video_rate_control =
            options.quality_mode == QualityControlMode::TargetFileSize ||
            options.quality_mode == QualityControlMode::TargetBitrate;
        const bool codec_matches_request =
            options.video_encoder.empty() || options.video_encoder == "auto" ||
            encoder_family(options.video_encoder) == to_lower(media.video->codec_name);

        const bool can_copy_video =
            options.smart_remux && !needs_video_filter && !needs_video_rate_control &&
            codec_matches_request &&
            is_video_codec_compatible(plan.target_container, media.video->codec_id);

        if (can_copy_video) {
            plan.video_action = StreamAction::Copy;
            plan.resolved_video_encoder = "copy";
            if (options.start_sec.has_value() || options.end_sec.has_value()) {
                plan.warnings.push_back(
                    "无损直通裁剪将按最近关键帧对齐；如需帧级精确裁剪，请关闭「智能无损直通」。");
            }
        } else {
            plan.video_action = StreamAction::Transcode;
            plan.resolved_video_encoder = resolve_video_encoder(
                plan.target_container, options.video_encoder, options.prefer_hardware, caps,
                plan.using_hardware_encoder);
            if (plan.resolved_video_encoder.empty()) {
                return Result<ExecutionPlan>::fail(
                    ErrorCode::UnsupportedCodec,
                    "No compatible video encoder available for container '" +
                        plan.target_container + "'");
            }
        }
    } else {
        plan.video_action = StreamAction::Drop;
    }

    // Determine audio stream action
    if (!options.strip_audio && media.has_audio()) {
        const bool needs_audio_filter =
            options.sample_rate > 0 || options.channels > 0 || options.normalize_loudness;
        const bool needs_audio_size_cap =
            options.quality_mode == QualityControlMode::TargetFileSize &&
            plan.video_action == StreamAction::Drop;
        const bool codec_matches_request =
            options.audio_encoder.empty() || options.audio_encoder == "auto" ||
            encoder_family(options.audio_encoder) == to_lower(media.audio->codec_name);

        const bool can_copy_audio =
            options.smart_remux && !needs_audio_filter && !needs_audio_size_cap &&
            codec_matches_request &&
            is_audio_codec_compatible(plan.target_container, media.audio->codec_id);

        if (can_copy_audio) {
            plan.audio_action = StreamAction::Copy;
            plan.resolved_audio_encoder = "copy";
        } else {
            plan.audio_action = StreamAction::Transcode;
            plan.resolved_audio_encoder =
                resolve_audio_encoder(plan.target_container, options.audio_encoder, caps);
            if (plan.resolved_audio_encoder.empty()) {
                return Result<ExecutionPlan>::fail(
                    ErrorCode::UnsupportedCodec,
                    "No compatible audio encoder available for container '" +
                        plan.target_container + "'");
            }
        }
    } else {
        plan.audio_action = StreamAction::Drop;
    }

    if (plan.video_action == StreamAction::Drop && plan.audio_action == StreamAction::Drop) {
        return Result<ExecutionPlan>::fail(
            ErrorCode::PlanFailed,
            "No output streams left to write (input lacks required audio/video track or audio was stripped)");
    }

    // Bitrate planning (especially TargetFileSize)
    plan.planned_audio_bitrate_bps = options.audio_bitrate_bps > 0 ? options.audio_bitrate_bps : 192000;
    if (options.quality_mode == QualityControlMode::TargetBitrate &&
        plan.video_action == StreamAction::Transcode) {
        plan.planned_video_bitrate_bps =
            options.video_bitrate_bps > 0 ? options.video_bitrate_bps : 2000000;
        plan.planned_video_maxrate_bps =
            static_cast<std::int64_t>(static_cast<double>(plan.planned_video_bitrate_bps) * 1.25);
        plan.planned_video_bufsize_bps = plan.planned_video_bitrate_bps * 2;
    } else if (options.quality_mode == QualityControlMode::TargetFileSize) {
        if (options.target_size_bytes == 0) {
            return Result<ExecutionPlan>::fail(ErrorCode::InvalidArgument,
                                               "Target file size must be greater than 0");
        }
        if (plan.effective_duration_sec <= 0.1) {
            return Result<ExecutionPlan>::fail(
                ErrorCode::PlanFailed,
                "Cannot calculate target-size bitrate for media with unknown or near-zero duration");
        }

        // Reserve 4% for container muxing overhead and metadata/cover atoms
        const double total_bps =
            (static_cast<double>(options.target_size_bytes) * 8.0 * 0.96) /
            plan.effective_duration_sec;

        if (plan.video_action == StreamAction::Transcode) {
            std::int64_t audio_bps = 0;
            if (plan.audio_action == StreamAction::Transcode) {
                const double max_audio_share = total_bps * 0.25;
                audio_bps = static_cast<std::int64_t>(
                    std::clamp(static_cast<double>(plan.planned_audio_bitrate_bps), 32000.0,
                               std::max(32000.0, std::min(192000.0, max_audio_share))));
                plan.planned_audio_bitrate_bps = audio_bps;
            } else if (plan.audio_action == StreamAction::Copy && media.has_audio()) {
                audio_bps = media.audio->bitrate_bps > 0 ? media.audio->bitrate_bps : 128000;
            }

            const double video_bps = total_bps - static_cast<double>(audio_bps);
            constexpr double kMinVideoBps = 64000.0;
            if (video_bps < kMinVideoBps) {
                const double min_bytes =
                    ((kMinVideoBps + static_cast<double>(audio_bps)) * plan.effective_duration_sec) /
                    (8.0 * 0.96);
                return Result<ExecutionPlan>::fail(
                    ErrorCode::PlanFailed,
                    "目标文件体积过小，无法在当前时长下保持基本画质（建议至少 " +
                        format_mb(min_bytes) + "）");
            }
            plan.planned_video_bitrate_bps = static_cast<std::int64_t>(video_bps);
            plan.planned_video_maxrate_bps = static_cast<std::int64_t>(video_bps * 1.25);
            plan.planned_video_bufsize_bps = static_cast<std::int64_t>(video_bps * 2.0);
            plan.use_two_pass =
                options.two_pass && encoder_supports_in_memory_twopass(plan.resolved_video_encoder);
        } else if (plan.audio_action == StreamAction::Transcode) {
            if (is_lossless_audio_encoder(plan.resolved_audio_encoder)) {
                plan.warnings.push_back(
                    "无损音频编码（FLAC/WAV/ALAC）不支持按目标文件体积压缩，将按标准无损输出。");
            } else {
                const auto clamped_bps =
                    static_cast<std::int64_t>(std::clamp(total_bps, 32000.0, 320000.0));
                plan.planned_audio_bitrate_bps = clamped_bps;
            }
        }
    }

    // Cover art eligibility
    plan.supports_cover = container_supports_cover(plan.target_container);
    const bool wants_cover =
        (options.cover_mode == CoverMode::KeepOriginal && media.has_attached_cover) ||
        (options.cover_mode == CoverMode::ExtractVideoFrame && media.has_video()) ||
        (options.cover_mode == CoverMode::ExternalImage && !options.external_cover_path.empty());

    if (wants_cover) {
        if (plan.supports_cover) {
            plan.embed_cover = true;
        } else {
            plan.embed_cover = false;
            plan.warnings.push_back("目标容器 " + plan.target_container +
                                    " 不支持标准内嵌封面流，已自动跳过封面写入。");
        }
    }

    plan.is_pure_remux = (plan.video_action != StreamAction::Transcode) &&
                         (plan.audio_action != StreamAction::Transcode);

    // Explain why Smart Remux was not triggered & whether one-click restore is possible
    if (!plan.is_pure_remux) {
        const bool v_compat =
            !media.has_video() || audio_only_target ||
            is_video_codec_compatible(plan.target_container, media.video->codec_id);
        const bool a_compat =
            !media.has_audio() || options.strip_audio ||
            is_audio_codec_compatible(plan.target_container, media.audio->codec_id);
        plan.can_restore_remux = v_compat && a_compat;

        if (!v_compat && media.has_video() && !audio_only_target) {
            plan.remux_reason = "源视频编码 (" + media.video->codec_name + ") 不被 " +
                                plan.target_container + " 容器原生支持，需重新编码";
        } else if (!a_compat && media.has_audio() && !options.strip_audio) {
            plan.remux_reason = "源音频编码 (" + media.audio->codec_name + ") 不被 " +
                                plan.target_container + " 容器原生支持，需重新编码";
        } else if (!options.smart_remux) {
            plan.remux_reason = "已关闭「智能无损直通」开关";
        } else if (options.quality_mode == QualityControlMode::TargetFileSize) {
            plan.remux_reason = "已启用按目标体积压缩，需重新编码以精准控码";
        } else if (options.quality_mode == QualityControlMode::TargetBitrate) {
            plan.remux_reason = "已指定目标视频码率，需重新编码";
        } else if (options.width > 0 || options.height > 0 || options.fps > 0.0) {
            plan.remux_reason = "已调整画面分辨率或帧率，需重新编码";
        } else if (options.normalize_loudness || options.sample_rate > 0 || options.channels > 0) {
            plan.remux_reason = "已启用音频重采样、声道转换或响度标准化";
        } else {
            plan.remux_reason = "已手动指定不同编解码器，将执行转码";
        }
    }

    // Estimate output file size for user preview
    const double dur_ratio =
        (src_dur > 0.1 && plan.effective_duration_sec > 0.0)
            ? std::clamp(plan.effective_duration_sec / src_dur, 0.01, 1.0)
            : 1.0;
    if (options.quality_mode == QualityControlMode::TargetFileSize &&
        options.target_size_bytes > 0) {
        plan.estimated_output_bytes = options.target_size_bytes;
    } else if (plan.is_pure_remux) {
        if (plan.video_action == StreamAction::Copy && plan.audio_action == StreamAction::Copy) {
            plan.estimated_output_bytes =
                static_cast<std::uint64_t>(static_cast<double>(media.file_size_bytes) * dur_ratio);
        } else if (plan.audio_action == StreamAction::Copy && media.has_audio()) {
            const double abps = media.audio->bitrate_bps > 0 ? static_cast<double>(media.audio->bitrate_bps)
                                                             : 160000.0;
            plan.estimated_output_bytes =
                static_cast<std::uint64_t>((abps / 8.0) * plan.effective_duration_sec * 1.02);
        } else if (plan.video_action == StreamAction::Copy && media.has_video()) {
            const double vbps = media.video->bitrate_bps > 0
                                    ? static_cast<double>(media.video->bitrate_bps)
                                    : std::max(500000.0, static_cast<double>(media.overall_bitrate_bps) * 0.88);
            plan.estimated_output_bytes =
                static_cast<std::uint64_t>((vbps / 8.0) * plan.effective_duration_sec * 1.02);
        }
    } else {
        double est_bps = 0.0;
        if (plan.video_action == StreamAction::Copy && media.has_video()) {
            est_bps += media.video->bitrate_bps > 0 ? static_cast<double>(media.video->bitrate_bps)
                                                    : static_cast<double>(media.overall_bitrate_bps) * 0.85;
        } else if (plan.video_action == StreamAction::Transcode && media.has_video()) {
            if (plan.planned_video_bitrate_bps > 0) {
                est_bps += static_cast<double>(plan.planned_video_bitrate_bps);
            } else {
                const double base_v = media.video->bitrate_bps > 0
                                          ? static_cast<double>(media.video->bitrate_bps)
                                          : std::max(800000.0, static_cast<double>(media.overall_bitrate_bps) * 0.85);
                const double crf_factor = std::pow(2.0, (22.0 - static_cast<double>(options.crf)) / 6.0);
                const double codec_factor =
                    (plan.resolved_video_encoder.find("265") != std::string::npos ||
                     plan.resolved_video_encoder.find("vp9") != std::string::npos)
                        ? 0.68
                        : 1.0;
                double scale_factor = 1.0;
                if (options.height > 0 && media.video->height > 0 && options.height < media.video->height) {
                    const double r = static_cast<double>(options.height) / static_cast<double>(media.video->height);
                    scale_factor = std::clamp(r * r, 0.15, 1.0);
                }
                est_bps += std::max(120000.0, base_v * crf_factor * codec_factor * scale_factor);
            }
        }
        if (plan.audio_action == StreamAction::Copy && media.has_audio()) {
            est_bps += media.audio->bitrate_bps > 0 ? static_cast<double>(media.audio->bitrate_bps) : 160000.0;
        } else if (plan.audio_action == StreamAction::Transcode) {
            if (plan.resolved_audio_encoder == "pcm_s16le") {
                const int sr = options.sample_rate > 0 ? options.sample_rate
                                                       : (media.has_audio() ? media.audio->sample_rate : 44100);
                const int ch = options.channels > 0 ? options.channels
                                                    : (media.has_audio() ? media.audio->channels : 2);
                est_bps += static_cast<double>(sr) * static_cast<double>(ch) * 16.0;
            } else if (plan.resolved_audio_encoder == "flac" || plan.resolved_audio_encoder == "alac") {
                est_bps += 850000.0;
            } else {
                est_bps += static_cast<double>(plan.planned_audio_bitrate_bps > 0
                                                   ? plan.planned_audio_bitrate_bps
                                                   : 192000);
            }
        }
        plan.estimated_output_bytes =
            static_cast<std::uint64_t>((est_bps / 8.0) * plan.effective_duration_sec * 1.03);
    }

    // Build readable plan summary for UI & CLI
    std::ostringstream summary;
    if (plan.is_pure_remux) {
        if (plan.video_action == StreamAction::Copy && plan.audio_action == StreamAction::Copy) {
            summary << "智能无损直通（音视频零重编码拷贝 → " << plan.target_container << "）";
        } else if (plan.video_action == StreamAction::Copy) {
            summary << "智能无损直通（纯视频拷贝，已去除音轨 → " << plan.target_container << "）";
        } else {
            summary << "智能无损直通（秒级提取原始音轨 → " << plan.target_container << "）";
        }
    } else {
        summary << "转码输出 " << plan.target_container << " [";
        if (plan.video_action == StreamAction::Copy) {
            summary << "视频:无损直通";
        } else if (plan.video_action == StreamAction::Transcode) {
            summary << "视频:" << plan.resolved_video_encoder;
            if (plan.using_hardware_encoder) summary << "(HW)";
            if (plan.use_two_pass) summary << " 2-Pass";
        }
        if (plan.video_action != StreamAction::Drop && plan.audio_action != StreamAction::Drop) {
            summary << " + ";
        }
        if (plan.audio_action == StreamAction::Copy) {
            summary << "音频:无损直通";
        } else if (plan.audio_action == StreamAction::Transcode) {
            summary << "音频:" << plan.resolved_audio_encoder;
            if (options.normalize_loudness) summary << "+响度均衡";
        } else if (options.strip_audio) {
            summary << " · 已静音";
        }
        summary << "]";
    }
    plan.summary = summary.str();

    return Result<ExecutionPlan>::ok(std::move(plan));
}

}  // namespace f2o
