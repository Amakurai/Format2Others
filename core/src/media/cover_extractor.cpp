#include "f2o/media/cover_extractor.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace f2o {

namespace {

int find_real_video_stream(const AVFormatContext* ctx) {
    for (unsigned int i = 0; i < ctx->nb_streams; ++i) {
        const AVStream* st = ctx->streams[i];
        if (st && st->codecpar && st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
            (st->disposition & AV_DISPOSITION_ATTACHED_PIC) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int round_even(int v) {
    v = std::max(2, v);
    return (v / 2) * 2;
}

}  // namespace

Result<CoverImage> CoverExtractor::extract_video_frame(const std::filesystem::path& video_path,
                                                       double timestamp_sec,
                                                       int max_dim) {
    auto in_res = ff::open_input(video_path);
    if (!in_res) {
        return Result<CoverImage>::fail(std::move(in_res).error());
    }
    auto in_ctx = std::move(in_res).value();

    const int vidx = find_real_video_stream(in_ctx.get());
    if (vidx < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "No video stream available for frame extraction");
    }

    AVStream* st = in_ctx->streams[vidx];
    const AVCodec* decoder = avcodec_find_decoder(st->codecpar->codec_id);
    if (decoder == nullptr) {
        return Result<CoverImage>::fail(ErrorCode::UnsupportedCodec,
                                        "No decoder found for video stream");
    }

    ff::CodecContextPtr dec_ctx(avcodec_alloc_context3(decoder));
    if (!dec_ctx) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed, "Failed to allocate decoder");
    }
    int ret = avcodec_parameters_to_context(dec_ctx.get(), st->codecpar);
    if (ret < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to copy decoder params: " + ff::err2str(ret), ret);
    }
    ret = avcodec_open2(dec_ctx.get(), decoder, nullptr);
    if (ret < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to open video decoder: " + ff::err2str(ret), ret);
    }

    const double clamped_ts = std::max(0.0, timestamp_sec);
    const std::int64_t target_pts = ff::sec_to_ts(clamped_ts, st->time_base);
    if (clamped_ts > 0.0) {
        av_seek_frame(in_ctx.get(), vidx, target_pts, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(dec_ctx.get());
    }

    auto pkt = ff::make_packet();
    auto frame = ff::make_frame();
    auto chosen_frame = ff::make_frame();
    bool has_chosen = false;

    auto decode_pending = [&]() -> bool {
        while (true) {
            int r = avcodec_receive_frame(dec_ctx.get(), frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return false;
            }
            if (r < 0) {
                return false;
            }
            av_frame_unref(chosen_frame.get());
            av_frame_move_ref(chosen_frame.get(), frame.get());
            has_chosen = true;

            const std::int64_t pts = chosen_frame->best_effort_timestamp;
            if (clamped_ts <= 0.0 || pts == AV_NOPTS_VALUE || pts >= target_pts) {
                return true;
            }
        }
    };

    bool reached_target = false;
    while (!reached_target && av_read_frame(in_ctx.get(), pkt.get()) >= 0) {
        if (pkt->stream_index == vidx) {
            if (avcodec_send_packet(dec_ctx.get(), pkt.get()) >= 0) {
                reached_target = decode_pending();
            }
        }
        av_packet_unref(pkt.get());
    }
    if (!reached_target) {
        avcodec_send_packet(dec_ctx.get(), nullptr);
        decode_pending();
    }

    if (!has_chosen || chosen_frame->width <= 0 || chosen_frame->height <= 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Could not decode a video frame at requested timestamp");
    }

    // Compute aspect-preserving target dimensions
    int out_w = chosen_frame->width;
    int out_h = chosen_frame->height;
    if (max_dim > 0 && (out_w > max_dim || out_h > max_dim)) {
        const double scale =
            static_cast<double>(max_dim) / static_cast<double>(std::max(out_w, out_h));
        out_w = round_even(static_cast<int>(out_w * scale));
        out_h = round_even(static_cast<int>(out_h * scale));
    } else {
        out_w = round_even(out_w);
        out_h = round_even(out_h);
    }

    const AVPixelFormat src_fmt = static_cast<AVPixelFormat>(chosen_frame->format);
    const AVPixelFormat dst_fmt = AV_PIX_FMT_YUVJ420P;

    ff::SwsContextPtr sws(sws_getContext(chosen_frame->width, chosen_frame->height, src_fmt, out_w,
                                         out_h, dst_fmt, SWS_BILINEAR, nullptr, nullptr, nullptr));
    if (!sws) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to initialize swscale for thumbnail");
    }

    auto scaled = ff::make_frame();
    scaled->format = dst_fmt;
    scaled->width = out_w;
    scaled->height = out_h;
    ret = av_frame_get_buffer(scaled.get(), 0);
    if (ret < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to allocate scaled frame: " + ff::err2str(ret),
                                        ret);
    }

    sws_scale(sws.get(), chosen_frame->data, chosen_frame->linesize, 0, chosen_frame->height,
              scaled->data, scaled->linesize);
    scaled->pts = 0;

    // Encode scaled frame to JPEG in memory
    const AVCodec* jpeg_enc = avcodec_find_encoder(AV_CODEC_ID_MJPEG);
    if (jpeg_enc == nullptr) {
        return Result<CoverImage>::fail(ErrorCode::UnsupportedCodec, "MJPEG encoder not available");
    }
    ff::CodecContextPtr enc_ctx(avcodec_alloc_context3(jpeg_enc));
    if (!enc_ctx) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to allocate MJPEG encoder context");
    }
    enc_ctx->pix_fmt = dst_fmt;
    enc_ctx->width = out_w;
    enc_ctx->height = out_h;
    enc_ctx->time_base = AVRational{1, 25};
    enc_ctx->strict_std_compliance = FF_COMPLIANCE_UNOFFICIAL;
    enc_ctx->flags |= AV_CODEC_FLAG_QSCALE;
    enc_ctx->global_quality = FF_QP2LAMBDA * 3;  // High-quality JPEG

    ret = avcodec_open2(enc_ctx.get(), jpeg_enc, nullptr);
    if (ret < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to open MJPEG encoder: " + ff::err2str(ret), ret);
    }

    ret = avcodec_send_frame(enc_ctx.get(), scaled.get());
    if (ret < 0) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                        "Failed to send frame to MJPEG encoder: " + ff::err2str(ret),
                                        ret);
    }
    avcodec_send_frame(enc_ctx.get(), nullptr);

    auto out_pkt = ff::make_packet();
    ret = avcodec_receive_packet(enc_ctx.get(), out_pkt.get());
    if (ret < 0 || out_pkt->size <= 0) {
        return Result<CoverImage>::fail(
            ErrorCode::CoverFailed,
            "Failed to receive JPEG packet: " + ff::err2str(ret), ret);
    }

    CoverImage img;
    img.codec_id = AV_CODEC_ID_MJPEG;
    img.mime_type = "image/jpeg";
    img.width = out_w;
    img.height = out_h;
    img.data.assign(out_pkt->data, out_pkt->data + out_pkt->size);
    return Result<CoverImage>::ok(std::move(img));
}

Result<CoverImage> CoverExtractor::extract_embedded_cover(
    const std::filesystem::path& media_path) {
    auto in_res = ff::open_input(media_path);
    if (!in_res) {
        return Result<CoverImage>::fail(std::move(in_res).error());
    }
    auto in_ctx = std::move(in_res).value();

    for (unsigned int i = 0; i < in_ctx->nb_streams; ++i) {
        const AVStream* st = in_ctx->streams[i];
        if (st && st->codecpar && (st->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0 &&
            st->attached_pic.size > 0 && st->attached_pic.data != nullptr) {
            CoverImage img;
            img.codec_id = static_cast<int>(st->codecpar->codec_id);
            img.mime_type = (img.codec_id == AV_CODEC_ID_PNG) ? "image/png" : "image/jpeg";
            img.width = st->codecpar->width;
            img.height = st->codecpar->height;
            img.data.assign(st->attached_pic.data, st->attached_pic.data + st->attached_pic.size);
            return Result<CoverImage>::ok(std::move(img));
        }
    }
    return Result<CoverImage>::fail(ErrorCode::CoverFailed,
                                    "No embedded cover art found in media file");
}

Result<CoverImage> CoverExtractor::load_external_image(const std::filesystem::path& image_path) {
    if (!std::filesystem::exists(image_path)) {
        return Result<CoverImage>::fail(ErrorCode::FileNotFound,
                                        "Cover image file not found: " + image_path.string());
    }
    std::ifstream ifs(image_path, std::ios::binary);
    if (!ifs) {
        return Result<CoverImage>::fail(ErrorCode::IoError,
                                        "Failed to open cover image: " + image_path.string());
    }
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)),
                                    std::istreambuf_iterator<char>());
    if (bytes.size() < 8) {
        return Result<CoverImage>::fail(ErrorCode::CoverFailed, "Cover image file is too small");
    }

    CoverImage img;
    if (bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4E && bytes[3] == 0x47) {
        img.codec_id = AV_CODEC_ID_PNG;
        img.mime_type = "image/png";
    } else if (bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) {
        img.codec_id = AV_CODEC_ID_MJPEG;
        img.mime_type = "image/jpeg";
    } else {
        return Result<CoverImage>::fail(ErrorCode::UnsupportedFormat,
                                        "Only JPEG and PNG cover images are supported");
    }

    // Probe image dimensions via FFmpeg if possible
    auto probe_res = ff::open_input(image_path);
    if (probe_res) {
        const auto& ctx = probe_res.value();
        if (ctx->nb_streams > 0 && ctx->streams[0]->codecpar != nullptr) {
            img.width = ctx->streams[0]->codecpar->width;
            img.height = ctx->streams[0]->codecpar->height;
        }
    }
    img.data = std::move(bytes);
    return Result<CoverImage>::ok(std::move(img));
}

Result<std::optional<CoverImage>> CoverExtractor::resolve_cover(const MediaInfo& media,
                                                                const TranscodeOptions& options,
                                                                const ExecutionPlan& plan) {
    if (!plan.embed_cover || !plan.supports_cover || options.cover_mode == CoverMode::None) {
        return Result<std::optional<CoverImage>>::ok(std::nullopt);
    }

    if (options.cover_mode == CoverMode::KeepOriginal) {
        if (!media.has_attached_cover) {
            return Result<std::optional<CoverImage>>::ok(std::nullopt);
        }
        auto res = extract_embedded_cover(media.path);
        if (!res) {
            return Result<std::optional<CoverImage>>::fail(std::move(res).error());
        }
        return Result<std::optional<CoverImage>>::ok(std::move(res).value());
    }

    if (options.cover_mode == CoverMode::ExtractVideoFrame) {
        if (!media.has_video()) {
            return Result<std::optional<CoverImage>>::ok(std::nullopt);
        }
        double ts = options.cover_frame_time_sec;
        if (ts < 0.0) {
            ts = plan.effective_start_sec + plan.effective_duration_sec * 0.15;
        }
        auto res = extract_video_frame(media.path, ts, 800);
        if (!res) {
            return Result<std::optional<CoverImage>>::fail(std::move(res).error());
        }
        return Result<std::optional<CoverImage>>::ok(std::move(res).value());
    }

    if (options.cover_mode == CoverMode::ExternalImage) {
        if (options.external_cover_path.empty()) {
            return Result<std::optional<CoverImage>>::ok(std::nullopt);
        }
        auto res = load_external_image(options.external_cover_path);
        if (!res) {
            return Result<std::optional<CoverImage>>::fail(std::move(res).error());
        }
        return Result<std::optional<CoverImage>>::ok(std::move(res).value());
    }

    return Result<std::optional<CoverImage>>::ok(std::nullopt);
}

MetadataMap MetadataHelper::merge_metadata(const MediaInfo& media,
                                           const TranscodeOptions& options) {
    MetadataMap merged;
    if (options.preserve_metadata) {
        merged = media.metadata;
    }
    for (const auto& [k, v] : options.metadata_overrides) {
        if (v.empty()) {
            merged.erase(k);
        } else {
            merged[k] = v;
        }
    }
    return merged;
}

void MetadataHelper::apply_metadata(AVFormatContext* out_ctx,
                                    AVStream* audio_stream,
                                    const MetadataMap& metadata,
                                    const std::string& target_container) {
    if (out_ctx == nullptr) {
        return;
    }
    const bool write_stream_tags = (target_container == "ogg" || target_container == "opus");
    for (const auto& [k, v] : metadata) {
        if (k.empty() || v.empty()) {
            continue;
        }
        // Skip internal muxer-specific keys like major_brand/compatible_brands/minor_version
        if (k == "major_brand" || k == "minor_version" || k == "compatible_brands" ||
            k == "encoder") {
            continue;
        }
        av_dict_set(&out_ctx->metadata, k.c_str(), v.c_str(), 0);
        if (write_stream_tags && audio_stream != nullptr) {
            av_dict_set(&audio_stream->metadata, k.c_str(), v.c_str(), 0);
        }
    }
    av_dict_set(&out_ctx->metadata, "encoder", "Format2Others (C++20/FFmpeg)", 0);
}

Result<AVStream*> MetadataHelper::add_cover_stream(AVFormatContext* out_ctx,
                                                   const CoverImage& cover) {
    if (out_ctx == nullptr || cover.data.empty()) {
        return Result<AVStream*>::fail(ErrorCode::InvalidArgument, "Invalid cover art arguments");
    }
    AVStream* st = avformat_new_stream(out_ctx, nullptr);
    if (st == nullptr) {
        return Result<AVStream*>::fail(ErrorCode::MuxFailed,
                                       "Failed to allocate cover art stream");
    }
    st->disposition |= AV_DISPOSITION_ATTACHED_PIC;
    st->time_base = AVRational{1, 90000};
    st->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
    st->codecpar->codec_id = static_cast<AVCodecID>(cover.codec_id);
    st->codecpar->width = cover.width > 0 ? cover.width : 640;
    st->codecpar->height = cover.height > 0 ? cover.height : 640;
    st->codecpar->format =
        (cover.codec_id == AV_CODEC_ID_PNG) ? AV_PIX_FMT_RGBA : AV_PIX_FMT_YUVJ420P;
    av_dict_set(&st->metadata, "comment", "Cover (front)", 0);
    return Result<AVStream*>::ok(st);
}

Result<void> MetadataHelper::write_cover_packet(AVFormatContext* out_ctx,
                                                AVStream* cover_stream,
                                                const CoverImage& cover) {
    if (out_ctx == nullptr || cover_stream == nullptr || cover.data.empty()) {
        return Result<void>::fail(ErrorCode::InvalidArgument, "Invalid cover packet arguments");
    }
    auto pkt = ff::make_packet();
    int ret = av_new_packet(pkt.get(), static_cast<int>(cover.data.size()));
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::MuxFailed,
                                  "Failed to allocate cover packet: " + ff::err2str(ret), ret);
    }
    std::memcpy(pkt->data, cover.data.data(), cover.data.size());
    pkt->stream_index = cover_stream->index;
    pkt->flags |= AV_PKT_FLAG_KEY;
    pkt->pts = 0;
    pkt->dts = 0;
    pkt->duration = 0;

    ret = av_interleaved_write_frame(out_ctx, pkt.get());
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::MuxFailed,
                                  "Failed to write cover art packet: " + ff::err2str(ret), ret);
    }
    return Result<void>::ok();
}

}  // namespace f2o
