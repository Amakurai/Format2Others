#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "f2o/common/result.hpp"
#include "f2o/ffmpeg/ffmpeg_raii.hpp"
#include "f2o/model/media_types.hpp"

namespace f2o {

struct CoverImage {
    std::vector<std::uint8_t> data;
    int codec_id = AV_CODEC_ID_MJPEG;  // AV_CODEC_ID_MJPEG or AV_CODEC_ID_PNG
    std::string mime_type = "image/jpeg";
    int width = 0;
    int height = 0;
};

class CoverExtractor {
public:
    /// Seek to timestamp_sec in a video file, decode the nearest frame, scale to max_dim
    /// preserving aspect ratio, and encode as JPEG in memory via libavcodec + libswscale.
    [[nodiscard]] static Result<CoverImage> extract_video_frame(
        const std::filesystem::path& video_path,
        double timestamp_sec,
        int max_dim = 800);

    /// Read an existing AV_DISPOSITION_ATTACHED_PIC stream from an audio/video file.
    [[nodiscard]] static Result<CoverImage> extract_embedded_cover(
        const std::filesystem::path& media_path);

    /// Load a JPEG or PNG image file from disk for embedding as cover art.
    [[nodiscard]] static Result<CoverImage> load_external_image(
        const std::filesystem::path& image_path);

    /// Resolve the desired cover art according to TranscodeOptions & ExecutionPlan.
    [[nodiscard]] static Result<std::optional<CoverImage>> resolve_cover(
        const MediaInfo& media,
        const TranscodeOptions& options,
        const ExecutionPlan& plan);
};

class MetadataHelper {
public:
    [[nodiscard]] static MetadataMap merge_metadata(const MediaInfo& media,
                                                    const TranscodeOptions& options);

    static void apply_metadata(AVFormatContext* out_ctx,
                               AVStream* audio_stream,
                               const MetadataMap& metadata,
                               const std::string& target_container);

    /// Create an AV_DISPOSITION_ATTACHED_PIC video stream on the output format context.
    [[nodiscard]] static Result<AVStream*> add_cover_stream(AVFormatContext* out_ctx,
                                                            const CoverImage& cover);

    /// Write the cover image packet into the muxer after avformat_write_header().
    [[nodiscard]] static Result<void> write_cover_packet(AVFormatContext* out_ctx,
                                                         AVStream* cover_stream,
                                                         const CoverImage& cover);
};

}  // namespace f2o
