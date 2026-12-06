#include "f2o/probe/media_prober.hpp"

#include <algorithm>
#include <array>
#include <cctype>

#include "f2o/ffmpeg/ffmpeg_raii.hpp"

namespace f2o {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void collect_metadata(const AVDictionary* dict, MetadataMap& out, bool overwrite) {
    if (dict == nullptr) {
        return;
    }
    const AVDictionaryEntry* entry = nullptr;
    while ((entry = av_dict_get(dict, "", entry, AV_DICT_IGNORE_SUFFIX)) != nullptr) {
        if (entry->key == nullptr || entry->value == nullptr) {
            continue;
        }
        const std::string key = to_lower(entry->key);
        if (overwrite || out.find(key) == out.end()) {
            out[key] = entry->value;
        }
    }
}

std::string describe_channel_layout(const AVChannelLayout& layout) {
    std::array<char, 64> buf{};
    if (av_channel_layout_describe(&layout, buf.data(), buf.size()) >= 0) {
        return std::string(buf.data());
    }
    return std::to_string(layout.nb_channels) + "ch";
}

}  // namespace

Result<MediaInfo> MediaProber::probe(const std::filesystem::path& path) {
    auto ctx_res = ff::open_input(path);
    if (!ctx_res) {
        return Result<MediaInfo>::fail(std::move(ctx_res).error());
    }
    auto ctx = std::move(ctx_res).value();

    MediaInfo info;
    info.path = path;

    std::error_code ec;
    info.file_size_bytes = std::filesystem::file_size(path, ec);

    if (ctx->iformat != nullptr && ctx->iformat->name != nullptr) {
        info.container_format = ctx->iformat->name;
    }

    if (ctx->duration != AV_NOPTS_VALUE && ctx->duration > 0) {
        info.duration_sec = static_cast<double>(ctx->duration) / static_cast<double>(AV_TIME_BASE);
    }
    info.overall_bitrate_bps = ctx->bit_rate;

    collect_metadata(ctx->metadata, info.metadata, true);

    // Scan streams carefully: separate real video streams from AV_DISPOSITION_ATTACHED_PIC cover art.
    for (unsigned int i = 0; i < ctx->nb_streams; ++i) {
        const AVStream* st = ctx->streams[i];
        if (st == nullptr || st->codecpar == nullptr) {
            continue;
        }
        const AVCodecParameters* par = st->codecpar;

        // Fallback duration from stream duration if container duration is unavailable
        if (info.duration_sec <= 0.0 && st->duration != AV_NOPTS_VALUE && st->duration > 0) {
            info.duration_sec = ff::ts_to_sec(st->duration, st->time_base);
        }

        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            if ((st->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0) {
                if (!info.has_attached_cover) {
                    info.has_attached_cover = true;
                    info.cover_stream_index = static_cast<int>(i);
                }
                continue;
            }
            if (!info.video.has_value()) {
                VideoStreamInfo vs;
                vs.stream_index = static_cast<int>(i);
                vs.codec_id = static_cast<int>(par->codec_id);
                if (const char* cname = avcodec_get_name(par->codec_id)) {
                    vs.codec_name = cname;
                }
                vs.width = par->width;
                vs.height = par->height;
                vs.bitrate_bps = par->bit_rate;

                AVRational rate = av_guess_frame_rate(ctx.get(), const_cast<AVStream*>(st), nullptr);
                if (rate.num > 0 && rate.den > 0) {
                    vs.fps = av_q2d(rate);
                }
                const auto pix_fmt = static_cast<AVPixelFormat>(par->format);
                if (const char* pname = av_get_pix_fmt_name(pix_fmt)) {
                    vs.pixel_format = pname;
                }
                info.video = std::move(vs);
            }
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO) {
            // Ogg/Opus/Vorbis store metadata at audio stream level
            collect_metadata(st->metadata, info.metadata, false);

            if (!info.audio.has_value()) {
                AudioStreamInfo as;
                as.stream_index = static_cast<int>(i);
                as.codec_id = static_cast<int>(par->codec_id);
                if (const char* cname = avcodec_get_name(par->codec_id)) {
                    as.codec_name = cname;
                }
                as.sample_rate = par->sample_rate;
                as.channels = par->ch_layout.nb_channels;
                as.channel_layout = describe_channel_layout(par->ch_layout);
                as.bitrate_bps = par->bit_rate;
                const auto sfmt = static_cast<AVSampleFormat>(par->format);
                if (const char* sname = av_get_sample_fmt_name(sfmt)) {
                    as.sample_format = sname;
                }
                info.audio = std::move(as);
            }
        }
    }

    if (info.overall_bitrate_bps <= 0 && info.duration_sec > 0.0 && info.file_size_bytes > 0) {
        info.overall_bitrate_bps = static_cast<std::int64_t>(
            (static_cast<double>(info.file_size_bytes) * 8.0) / info.duration_sec);
    }

    return Result<MediaInfo>::ok(std::move(info));
}

const SystemCapabilities& CodecCapabilityDetector::detect() {
    static const SystemCapabilities caps = []() {
        ff::init_ffmpeg_logging();
        SystemCapabilities result;

        struct Candidate {
            const char* name;
            const char* family;
            bool is_video;
            bool is_hw;
            const char* desc;
        };

        const std::array<Candidate, 22> candidates = {{
            // Hardware video encoders
            {"h264_nvenc", "h264", true, true, "NVIDIA NVENC H.264"},
            {"hevc_nvenc", "hevc", true, true, "NVIDIA NVENC H.265/HEVC"},
            {"av1_nvenc", "av1", true, true, "NVIDIA NVENC AV1"},
            {"h264_videotoolbox", "h264", true, true, "Apple VideoToolbox H.264"},
            {"hevc_videotoolbox", "hevc", true, true, "Apple VideoToolbox H.265"},
            {"h264_qsv", "h264", true, true, "Intel Quick Sync H.264"},
            {"hevc_qsv", "hevc", true, true, "Intel Quick Sync H.265"},
            {"h264_vaapi", "h264", true, true, "VA-API H.264"},
            {"hevc_vaapi", "hevc", true, true, "VA-API H.265"},
            // Software video encoders
            {"libx264", "h264", true, false, "x264 Software H.264"},
            {"libx265", "hevc", true, false, "x265 Software H.265/HEVC"},
            {"libvpx-vp9", "vp9", true, false, "libvpx Software VP9"},
            {"libvpx", "vp8", true, false, "libvpx Software VP8"},
            {"libsvtav1", "av1", true, false, "SVT-AV1 Software AV1"},
            {"mpeg4", "mpeg4", true, false, "FFmpeg Native MPEG-4"},
            // Audio encoders
            {"aac", "aac", false, false, "FFmpeg Native AAC"},
            {"libmp3lame", "mp3", false, false, "LAME MP3"},
            {"flac", "flac", false, false, "Native Lossless FLAC"},
            {"libopus", "opus", false, false, "libopus Opus"},
            {"libvorbis", "vorbis", false, false, "libvorbis Ogg Vorbis"},
            {"alac", "alac", false, false, "Apple Lossless ALAC"},
            {"pcm_s16le", "pcm", false, false, "Uncompressed 16-bit PCM WAV"},
        }};

        for (const auto& c : candidates) {
            if (avcodec_find_encoder_by_name(c.name) != nullptr) {
                EncoderCapability cap{c.name, c.family, c.is_video, c.is_hw, c.desc};
                if (c.is_video) {
                    result.video_encoders.push_back(std::move(cap));
                } else {
                    result.audio_encoders.push_back(std::move(cap));
                }
            }
        }
        return result;
    }();
    return caps;
}

}  // namespace f2o
