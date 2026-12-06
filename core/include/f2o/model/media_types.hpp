#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace f2o {

using MetadataMap = std::map<std::string, std::string>;

enum class ConvertMode : std::uint8_t {
    VideoToVideo = 0,
    AudioToAudio = 1,
    VideoToAudio = 2
};

enum class QualityControlMode : std::uint8_t {
    Crf = 0,
    TargetBitrate = 1,
    TargetFileSize = 2
};

enum class CoverMode : std::uint8_t {
    KeepOriginal = 0,
    ExtractVideoFrame = 1,
    ExternalImage = 2,
    None = 3
};

enum class StreamAction : std::uint8_t {
    Drop = 0,
    Copy = 1,
    Transcode = 2
};

enum class TaskState : std::uint8_t {
    Queued = 0,
    Planning = 1,
    Running = 2,
    Completed = 3,
    Failed = 4,
    Canceled = 5
};

struct VideoStreamInfo {
    int stream_index = -1;
    int codec_id = 0;  // AVCodecID
    std::string codec_name;
    int width = 0;
    int height = 0;
    double fps = 0.0;
    std::int64_t bitrate_bps = 0;
    std::string pixel_format;
};

struct AudioStreamInfo {
    int stream_index = -1;
    int codec_id = 0;  // AVCodecID
    std::string codec_name;
    int sample_rate = 0;
    int channels = 0;
    std::string channel_layout;
    std::int64_t bitrate_bps = 0;
    std::string sample_format;
};

struct MediaInfo {
    std::filesystem::path path;
    std::uint64_t file_size_bytes = 0;
    std::string container_format;
    double duration_sec = 0.0;
    std::int64_t overall_bitrate_bps = 0;

    std::optional<VideoStreamInfo> video;
    std::optional<AudioStreamInfo> audio;
    bool has_attached_cover = false;
    int cover_stream_index = -1;

    MetadataMap metadata;

    [[nodiscard]] bool has_video() const noexcept { return video.has_value(); }
    [[nodiscard]] bool has_audio() const noexcept { return audio.has_value(); }
};

struct EncoderCapability {
    std::string name;
    std::string codec_family;  // e.g. "h264", "hevc", "vp9", "aac", "mp3", "flac", "opus"
    bool is_video = true;
    bool is_hardware = false;
    std::string description;
};

struct SystemCapabilities {
    std::vector<EncoderCapability> video_encoders;
    std::vector<EncoderCapability> audio_encoders;

    [[nodiscard]] bool has_encoder(const std::string& name) const;
};

struct TranscodeOptions {
    ConvertMode mode = ConvertMode::VideoToVideo;
    std::string target_container = "mp4";  // mp4, mkv, mov, webm, m4a, mp3, flac, ogg, opus, wav

    // Smart Remux (stream copy when compatible and no re-encode filter requested)
    bool smart_remux = true;

    // Video settings
    std::string video_encoder = "auto";  // auto, libx264, libx265, libvpx-vp9, h264_nvenc, etc.
    bool prefer_hardware = false;
    int width = 0;   // 0 = keep original
    int height = 0;  // 0 = keep original (if only one of width/height set, keep aspect ratio)
    double fps = 0.0;  // 0 = keep original
    QualityControlMode quality_mode = QualityControlMode::Crf;
    int crf = 22;  // 0..51 (lower = higher quality)
    std::int64_t video_bitrate_bps = 0;  // used in TargetBitrate mode
    std::string encoder_preset = "medium";  // ultrafast..veryslow for x264/x265

    // Target file size compression
    std::uint64_t target_size_bytes = 0;  // used when quality_mode == TargetFileSize
    bool two_pass = true;

    // Audio settings
    bool strip_audio = false;  // Mute / remove audio track
    std::string audio_encoder = "auto";  // auto, aac, libmp3lame, flac, libopus, libvorbis, pcm_s16le
    int sample_rate = 0;  // 0 = keep original
    int channels = 0;     // 0 = keep original (1=mono, 2=stereo)
    std::int64_t audio_bitrate_bps = 192000;
    bool normalize_loudness = false;  // EBU R128 loudnorm via libavfilter
    double target_lufs = -16.0;

    // Trim / clipping (seconds)
    std::optional<double> start_sec;
    std::optional<double> end_sec;

    // Metadata & cover art
    bool preserve_metadata = true;
    MetadataMap metadata_overrides;
    CoverMode cover_mode = CoverMode::KeepOriginal;
    double cover_frame_time_sec = -1.0;  // < 0 means auto (15% of trimmed duration)
    std::filesystem::path external_cover_path;
};

struct ExecutionPlan {
    std::string target_container;
    std::string muxer_format_name;  // FFmpeg short muxer name (e.g. "mp4", "matroska", "ipod", "mp3")

    StreamAction video_action = StreamAction::Drop;
    StreamAction audio_action = StreamAction::Drop;

    std::string resolved_video_encoder;
    std::string resolved_audio_encoder;
    bool using_hardware_encoder = false;

    double effective_start_sec = 0.0;
    double effective_end_sec = 0.0;
    double effective_duration_sec = 0.0;

    std::int64_t planned_video_bitrate_bps = 0;
    std::int64_t planned_video_maxrate_bps = 0;
    std::int64_t planned_video_bufsize_bps = 0;
    std::int64_t planned_audio_bitrate_bps = 0;
    bool use_two_pass = false;

    bool embed_cover = false;
    bool supports_cover = false;
    bool is_pure_remux = false;
    bool can_restore_remux = false;
    std::string remux_reason;
    std::uint64_t estimated_output_bytes = 0;

    std::string summary;
    std::vector<std::string> warnings;
};

struct ProgressInfo {
    double percent = 0.0;          // 0.0 .. 100.0
    double processed_sec = 0.0;
    double total_sec = 0.0;
    double speed_x = 0.0;          // e.g. 4.5x realtime
    double eta_sec = -1.0;         // < 0 means unknown
    std::uint64_t output_bytes = 0;
    int current_pass = 1;
    int total_passes = 1;
};

struct ConversionStats {
    std::filesystem::path output_path;
    std::uint64_t input_bytes = 0;
    std::uint64_t output_bytes = 0;
    double elapsed_sec = 0.0;
    double output_duration_sec = 0.0;
    bool was_remux = false;
    std::string summary;
};

[[nodiscard]] std::string to_string(ConvertMode mode);
[[nodiscard]] std::string to_string(TaskState state);
[[nodiscard]] std::string to_string(StreamAction action);

}  // namespace f2o
