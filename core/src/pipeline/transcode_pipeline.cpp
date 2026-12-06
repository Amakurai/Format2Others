#include "f2o/pipeline/transcode_pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <string>

#include "f2o/ffmpeg/ffmpeg_raii.hpp"
#include "f2o/media/cover_extractor.hpp"
#include "f2o/pipeline/filter_graph.hpp"
#include "f2o/platform/path_provider.hpp"

namespace f2o {

namespace {

struct StagingCleanup {
    std::filesystem::path path;
    bool committed = false;
    ~StagingCleanup() {
        if (!committed && !path.empty()) {
            std::error_code ec;
            std::filesystem::remove(path, ec);
        }
    }
};

/// Ensures enc_ctx->stats_in is cleared before avcodec_free_context() runs,
/// since pass1_stats std::string owns the memory.
struct StatsInGuard {
    AVCodecContext* ctx = nullptr;
    ~StatsInGuard() {
        if (ctx != nullptr) {
            ctx->stats_in = nullptr;
        }
    }
};

int round_even(int v) {
    v = std::max(2, v);
    return (v / 2) * 2;
}

void compute_output_dimensions(int src_w, int src_h, int req_w, int req_h, int& out_w, int& out_h) {
    if (req_w > 0 && req_h > 0) {
        out_w = round_even(req_w);
        out_h = round_even(req_h);
    } else if (req_w > 0) {
        out_w = round_even(req_w);
        out_h = round_even(static_cast<int>(
            std::llround(static_cast<double>(src_h) * static_cast<double>(out_w) /
                         static_cast<double>(std::max(1, src_w)))));
    } else if (req_h > 0) {
        out_h = round_even(req_h);
        out_w = round_even(static_cast<int>(
            std::llround(static_cast<double>(src_w) * static_cast<double>(out_h) /
                         static_cast<double>(std::max(1, src_h)))));
    } else {
        out_w = round_even(src_w);
        out_h = round_even(src_h);
    }
}

AVPixelFormat choose_video_pix_fmt(const AVCodec* encoder) {
    if (encoder != nullptr && encoder->pix_fmts != nullptr) {
        for (const AVPixelFormat* p = encoder->pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
            if (*p == AV_PIX_FMT_YUV420P) {
                return AV_PIX_FMT_YUV420P;
            }
        }
        return encoder->pix_fmts[0];
    }
    return AV_PIX_FMT_YUV420P;
}

AVSampleFormat choose_audio_sample_fmt(const AVCodec* encoder, AVSampleFormat preferred) {
    if (encoder != nullptr && encoder->sample_fmts != nullptr) {
        for (const AVSampleFormat* p = encoder->sample_fmts; *p != AV_SAMPLE_FMT_NONE; ++p) {
            if (*p == preferred) {
                return preferred;
            }
        }
        return encoder->sample_fmts[0];
    }
    return AV_SAMPLE_FMT_FLTP;
}

int choose_audio_sample_rate(const AVCodec* encoder, int requested, int src_rate) {
    int target = requested > 0 ? requested : (src_rate > 0 ? src_rate : 44100);
    if (encoder == nullptr || encoder->supported_samplerates == nullptr) {
        return target;
    }
    int best = encoder->supported_samplerates[0];
    int best_diff = std::abs(best - target);
    for (const int* p = encoder->supported_samplerates; *p != 0; ++p) {
        if (*p == target) {
            return target;
        }
        const int diff = std::abs(*p - target);
        if (diff < best_diff) {
            best_diff = diff;
            best = *p;
        }
    }
    return best;
}

void choose_audio_channel_layout(const AVCodec* encoder,
                                 int requested_channels,
                                 const AVChannelLayout& src_layout,
                                 AVChannelLayout& out_layout) {
    int nb_ch = requested_channels > 0
                    ? requested_channels
                    : (src_layout.nb_channels > 0 ? src_layout.nb_channels : 2);
    nb_ch = std::clamp(nb_ch, 1, 8);

    if (encoder != nullptr && encoder->ch_layouts != nullptr) {
        for (const AVChannelLayout* p = encoder->ch_layouts; p->nb_channels != 0; ++p) {
            if (p->nb_channels == nb_ch) {
                av_channel_layout_copy(&out_layout, p);
                return;
            }
        }
        av_channel_layout_copy(&out_layout, &encoder->ch_layouts[0]);
        return;
    }
    av_channel_layout_default(&out_layout, nb_ch);
}

bool is_lossless_audio(const std::string& enc_name) {
    return enc_name == "flac" || enc_name == "pcm_s16le" || enc_name == "alac";
}

Result<ff::CodecContextPtr> open_video_encoder(const std::string& encoder_name,
                                               int out_w,
                                               int out_h,
                                               double fps,
                                               const TranscodeOptions& options,
                                               const ExecutionPlan& plan,
                                               bool global_header,
                                               int pass_number,  // 0=single, 1=pass1, 2=pass2
                                               std::string* pass2_stats_buf) {
    const AVCodec* enc = avcodec_find_encoder_by_name(encoder_name.c_str());
    if (!enc) {
        return Result<ff::CodecContextPtr>::fail(
            ErrorCode::UnsupportedCodec, "Video encoder not found: " + encoder_name);
    }

    ff::CodecContextPtr ctx(avcodec_alloc_context3(enc));
    if (!ctx) {
        return Result<ff::CodecContextPtr>::fail(ErrorCode::EncodeFailed,
                                                 "Failed to allocate video encoder context");
    }

    const double safe_fps = (fps > 0.5 && fps <= 240.0) ? fps : 30.0;
    ctx->width = out_w;
    ctx->height = out_h;
    ctx->pix_fmt = choose_video_pix_fmt(enc);
    ctx->framerate = av_d2q(safe_fps, 100000);
    ctx->time_base = av_inv_q(ctx->framerate);
    ctx->gop_size = std::max(12, static_cast<int>(std::lround(safe_fps * 2.0)));
    ctx->max_b_frames = (encoder_name == "libvpx-vp9" || encoder_name == "libvpx") ? 0 : 2;
    ctx->thread_count = 0;  // auto threads

    if (global_header) {
        ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    AVDictionary* raw_opts = nullptr;
    ff::DictionaryPtr opts;

    const bool is_x264 = (encoder_name == "libx264");
    const bool is_x265 = (encoder_name == "libx265");
    const bool is_vpx = (encoder_name == "libvpx-vp9" || encoder_name == "libvpx");

    if (is_x264 || is_x265) {
        const std::string preset = options.encoder_preset.empty() ? "medium" : options.encoder_preset;
        av_dict_set(&raw_opts, "preset", preset.c_str(), 0);
        if (is_x265) {
            av_dict_set(&raw_opts, "log-level", "error", 0);
        }
    } else if (is_vpx) {
        av_dict_set(&raw_opts, "deadline", "good", 0);
        av_dict_set(&raw_opts, "cpu-used", "4", 0);
        if (encoder_name == "libvpx-vp9") {
            av_dict_set(&raw_opts, "row-mt", "1", 0);
        }
    }

    if (options.quality_mode == QualityControlMode::Crf && pass_number == 0) {
        const int clamped_crf = std::clamp(options.crf, 0, 51);
        if (is_x264 || is_x265) {
            av_dict_set(&raw_opts, "crf", std::to_string(clamped_crf).c_str(), 0);
        } else if (is_vpx) {
            ctx->bit_rate = 0;
            av_dict_set(&raw_opts, "crf", std::to_string(clamped_crf).c_str(), 0);
        } else {
            ctx->flags |= AV_CODEC_FLAG_QSCALE;
            ctx->global_quality = FF_QP2LAMBDA * std::clamp(clamped_crf / 2, 2, 24);
        }
    } else {
        ctx->bit_rate = plan.planned_video_bitrate_bps > 0 ? plan.planned_video_bitrate_bps : 1500000;
        if (plan.planned_video_maxrate_bps > 0) {
            ctx->rc_max_rate = plan.planned_video_maxrate_bps;
        }
        if (plan.planned_video_bufsize_bps > 0) {
            ctx->rc_buffer_size = static_cast<int>(
                std::min<std::int64_t>(plan.planned_video_bufsize_bps,
                                       std::numeric_limits<int>::max()));
        }
    }

    if (pass_number == 1) {
        ctx->flags |= AV_CODEC_FLAG_PASS1;
    } else if (pass_number == 2 && pass2_stats_buf != nullptr && !pass2_stats_buf->empty()) {
        ctx->flags |= AV_CODEC_FLAG_PASS2;
        ctx->stats_in = pass2_stats_buf->data();
    }

    opts.reset(raw_opts);
    AVDictionary* opt_ptr = opts.release();
    int ret = avcodec_open2(ctx.get(), enc, &opt_ptr);
    opts.reset(opt_ptr);
    if (ret < 0) {
        ctx->stats_in = nullptr;
        return Result<ff::CodecContextPtr>::fail(
            ErrorCode::EncodeFailed,
            "Failed to open video encoder '" + encoder_name + "': " + ff::err2str(ret), ret);
    }

    return Result<ff::CodecContextPtr>::ok(std::move(ctx));
}

/// Pass 1 of in-memory 2-Pass video encoding (analyzes video complexity, produces stats_out).
Result<std::string> run_video_pass1(const MediaInfo& media,
                                    const TranscodeOptions& options,
                                    const ExecutionPlan& plan,
                                    std::stop_token stop_token,
                                    const ProgressCallback& progress_cb,
                                    std::chrono::steady_clock::time_point wall_start) {
    auto in_res = ff::open_input(media.path);
    if (!in_res) return Result<std::string>::fail(std::move(in_res).error());
    auto in_ctx = std::move(in_res).value();

    const int in_vidx = media.video->stream_index;
    AVStream* in_vst = in_ctx->streams[in_vidx];
    const AVCodec* vdec = avcodec_find_decoder(in_vst->codecpar->codec_id);
    if (!vdec) {
        return Result<std::string>::fail(ErrorCode::DecodeFailed, "Video decoder not found");
    }

    ff::CodecContextPtr vdec_ctx(avcodec_alloc_context3(vdec));
    int ret = avcodec_parameters_to_context(vdec_ctx.get(), in_vst->codecpar);
    if (ret < 0) {
        return Result<std::string>::fail(ErrorCode::DecodeFailed,
                                         "Failed to copy video decoder params: " + ff::err2str(ret),
                                         ret);
    }
    vdec_ctx->thread_count = 0;
    ret = avcodec_open2(vdec_ctx.get(), vdec, nullptr);
    if (ret < 0) {
        return Result<std::string>::fail(ErrorCode::DecodeFailed,
                                         "Failed to open video decoder: " + ff::err2str(ret), ret);
    }

    int out_w = 0;
    int out_h = 0;
    compute_output_dimensions(vdec_ctx->width, vdec_ctx->height, options.width, options.height,
                              out_w, out_h);
    const double target_fps =
        options.fps > 0.0 ? options.fps : (media.video->fps > 0.0 ? media.video->fps : 30.0);

    auto venc_res = open_video_encoder(plan.resolved_video_encoder, out_w, out_h, target_fps,
                                       options, plan, false, 1, nullptr);
    if (!venc_res) {
        return Result<std::string>::fail(std::move(venc_res).error());
    }
    auto venc_ctx = std::move(venc_res).value();

    VideoFilterGraph vfilter;
    VideoFilterConfig vfc;
    vfc.in_width = vdec_ctx->width;
    vfc.in_height = vdec_ctx->height;
    vfc.in_pix_fmt = vdec_ctx->pix_fmt;
    vfc.in_time_base = in_vst->time_base;
    vfc.in_sar = vdec_ctx->sample_aspect_ratio;
    vfc.out_width = out_w;
    vfc.out_height = out_h;
    vfc.out_fps = options.fps;
    vfc.out_pix_fmt = venc_ctx->pix_fmt;
    auto vf_res = vfilter.init(vfc);
    if (!vf_res) {
        return Result<std::string>::fail(std::move(vf_res).error());
    }

    const bool has_start = options.start_sec.has_value() && *options.start_sec > 0.0;
    const bool has_end = options.end_sec.has_value();
    const double start_sec = plan.effective_start_sec;
    const double end_sec = plan.effective_end_sec;
    const double total_sec =
        plan.effective_duration_sec > 0.0 ? plan.effective_duration_sec : media.duration_sec;

    if (has_start) {
        av_seek_frame(in_ctx.get(), -1, static_cast<std::int64_t>(start_sec * AV_TIME_BASE),
                      AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(vdec_ctx.get());
    }

    std::string pass_log;
    auto in_pkt = ff::make_packet();
    auto enc_pkt = ff::make_packet();
    auto dec_frame = ff::make_frame();
    auto filt_frame = ff::make_frame();

    std::optional<std::int64_t> first_v_pts;
    std::int64_t last_enc_pts = AV_NOPTS_VALUE;
    auto last_report = wall_start;
    bool video_done = false;

    auto drain_encoder = [&]() -> Result<void> {
        while (true) {
            int r = avcodec_receive_packet(venc_ctx.get(), enc_pkt.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::EncodeFailed,
                                          "Pass 1 encode error: " + ff::err2str(r), r);
            }
            if (venc_ctx->stats_out != nullptr) {
                pass_log.append(venc_ctx->stats_out);
            }
            av_packet_unref(enc_pkt.get());
        }
    };

    auto process_filtered = [&]() -> Result<void> {
        while (true) {
            int r = vfilter.pull_frame(filt_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Pass 1 filter pull error: " + ff::err2str(r), r);
            }
            std::int64_t pts = av_rescale_q(filt_frame->pts, vfilter.output_time_base(),
                                            venc_ctx->time_base);
            if (last_enc_pts != AV_NOPTS_VALUE && pts <= last_enc_pts) {
                pts = last_enc_pts + 1;
            }
            last_enc_pts = pts;
            filt_frame->pts = pts;
            filt_frame->pict_type = AV_PICTURE_TYPE_NONE;

            r = avcodec_send_frame(venc_ctx.get(), filt_frame.get());
            av_frame_unref(filt_frame.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::EncodeFailed,
                                          "Pass 1 send_frame error: " + ff::err2str(r), r);
            }
            auto dr = drain_encoder();
            if (!dr) return dr;
        }
    };

    auto drain_decoder = [&]() -> Result<void> {
        while (true) {
            int r = avcodec_receive_frame(vdec_ctx.get(), dec_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::DecodeFailed,
                                          "Pass 1 decode error: " + ff::err2str(r), r);
            }
            const std::int64_t pts = dec_frame->best_effort_timestamp;
            const double sec =
                (pts != AV_NOPTS_VALUE) ? ff::ts_to_sec(pts, in_vst->time_base) : 0.0;

            if (has_start && pts != AV_NOPTS_VALUE && sec < start_sec - 0.005) {
                av_frame_unref(dec_frame.get());
                continue;
            }
            if (has_end && pts != AV_NOPTS_VALUE && sec > end_sec + 0.005) {
                av_frame_unref(dec_frame.get());
                video_done = true;
                return Result<void>::ok();
            }

            if (!first_v_pts.has_value()) {
                first_v_pts = (pts != AV_NOPTS_VALUE) ? pts : 0;
            }
            dec_frame->pts = (pts != AV_NOPTS_VALUE) ? std::max<std::int64_t>(0, pts - *first_v_pts)
                                                     : 0;
            r = vfilter.push_frame(dec_frame.get());
            av_frame_unref(dec_frame.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Pass 1 filter push error: " + ff::err2str(r), r);
            }
            auto pr = process_filtered();
            if (!pr) return pr;

            if (progress_cb && total_sec > 0.0) {
                const auto now = std::chrono::steady_clock::now();
                if (now - last_report >= std::chrono::milliseconds(100)) {
                    last_report = now;
                    const double processed = std::max(0.0, sec - start_sec);
                    const double elapsed =
                        std::chrono::duration<double>(now - wall_start).count();
                    ProgressInfo prog;
                    prog.current_pass = 1;
                    prog.total_passes = 2;
                    prog.processed_sec = processed;
                    prog.total_sec = total_sec;
                    prog.percent = std::clamp((processed / total_sec) * 45.0, 0.0, 45.0);
                    prog.speed_x = elapsed > 0.01 ? (processed / elapsed) : 0.0;
                    progress_cb(prog);
                }
            }
        }
    };

    while (!video_done) {
        if (stop_token.stop_requested()) {
            return Result<std::string>::fail(ErrorCode::Canceled, "Canceled during Pass 1");
        }
        ret = av_read_frame(in_ctx.get(), in_pkt.get());
        if (ret == AVERROR_EOF) break;
        if (ret < 0) {
            return Result<std::string>::fail(ErrorCode::DecodeFailed,
                                             "Pass 1 read error: " + ff::err2str(ret), ret);
        }
        if (in_pkt->stream_index == in_vidx) {
            ret = avcodec_send_packet(vdec_ctx.get(), in_pkt.get());
            av_packet_unref(in_pkt.get());
            if (ret < 0 && ret != AVERROR(EAGAIN)) {
                return Result<std::string>::fail(ErrorCode::DecodeFailed,
                                                 "Pass 1 send_packet error: " + ff::err2str(ret),
                                                 ret);
            }
            auto dr = drain_decoder();
            if (!dr) return Result<std::string>::fail(std::move(dr).error());
        } else {
            av_packet_unref(in_pkt.get());
        }
    }

    // Flush Pass 1
    avcodec_send_packet(vdec_ctx.get(), nullptr);
    if (auto dr = drain_decoder(); !dr) return Result<std::string>::fail(std::move(dr).error());
    if (int fr = vfilter.push_frame(nullptr); fr < 0) {
        return Result<std::string>::fail(ErrorCode::FilterFailed,
                                         "Pass 1 filter flush error: " + ff::err2str(fr), fr);
    }
    if (auto pr = process_filtered(); !pr) return Result<std::string>::fail(std::move(pr).error());
    avcodec_send_frame(venc_ctx.get(), nullptr);
    if (auto dr = drain_encoder(); !dr) return Result<std::string>::fail(std::move(dr).error());

    // Capture any trailing pass1 stats attached after flush
    if (venc_ctx->stats_out != nullptr && pass_log.empty()) {
        pass_log.append(venc_ctx->stats_out);
    }

    return Result<std::string>::ok(std::move(pass_log));
}

}  // namespace

Result<ConversionStats> TranscodePipeline::run(const MediaInfo& media,
                                               const std::filesystem::path& output_path,
                                               const TranscodeOptions& options,
                                               const ExecutionPlan& plan,
                                               std::stop_token stop_token,
                                               const ProgressCallback& progress_cb) {
    const auto wall_start = std::chrono::steady_clock::now();

    if (stop_token.stop_requested()) {
        return Result<ConversionStats>::fail(ErrorCode::Canceled, "Task canceled before start");
    }

    // Resolve cover art before starting encoding
    auto cover_res = CoverExtractor::resolve_cover(media, options, plan);
    if (!cover_res) {
        return Result<ConversionStats>::fail(std::move(cover_res).error());
    }
    const auto cover_opt = std::move(cover_res).value();

    // Optional Pass 1 for high-accuracy target file size encoding
    std::string pass1_stats;
    int total_passes = 1;
    int current_pass = 1;
    if (plan.use_two_pass && plan.video_action == StreamAction::Transcode && media.has_video()) {
        total_passes = 2;
        auto p1 = run_video_pass1(media, options, plan, stop_token, progress_cb, wall_start);
        if (!p1) {
            return Result<ConversionStats>::fail(std::move(p1).error());
        }
        pass1_stats = std::move(p1).value();
        current_pass = 2;
    }

    auto in_res = ff::open_input(media.path);
    if (!in_res) {
        return Result<ConversionStats>::fail(std::move(in_res).error());
    }
    auto in_ctx = std::move(in_res).value();

    const auto staging_path = PathProvider::make_staging_path(output_path);
    StagingCleanup staging_guard{staging_path, false};

    auto out_res = ff::alloc_output(staging_path, plan.muxer_format_name);
    if (!out_res) {
        return Result<ConversionStats>::fail(std::move(out_res).error());
    }
    auto out_ctx = std::move(out_res).value();
    const bool global_header = (out_ctx->oformat->flags & AVFMT_GLOBALHEADER) != 0;

    // Video state
    int in_vidx = -1;
    AVStream* in_vst = nullptr;
    AVStream* out_vst = nullptr;
    ff::CodecContextPtr vdec_ctx;
    ff::CodecContextPtr venc_ctx;
    StatsInGuard stats_in_guard;
    VideoFilterGraph vfilter;

    if (media.has_video() && plan.video_action != StreamAction::Drop) {
        in_vidx = media.video->stream_index;
        in_vst = in_ctx->streams[in_vidx];
        out_vst = avformat_new_stream(out_ctx.get(), nullptr);
        if (!out_vst) {
            return Result<ConversionStats>::fail(ErrorCode::MuxFailed,
                                                 "Failed to create output video stream");
        }

        if (plan.video_action == StreamAction::Copy) {
            int ret = avcodec_parameters_copy(out_vst->codecpar, in_vst->codecpar);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::MuxFailed, "Failed to copy video stream params: " + ff::err2str(ret),
                    ret);
            }
            out_vst->codecpar->codec_tag = 0;
            out_vst->time_base = in_vst->time_base;
        } else {
            const AVCodec* vdec = avcodec_find_decoder(in_vst->codecpar->codec_id);
            if (!vdec) {
                return Result<ConversionStats>::fail(ErrorCode::DecodeFailed,
                                                     "Video decoder not found");
            }
            vdec_ctx.reset(avcodec_alloc_context3(vdec));
            int ret = avcodec_parameters_to_context(vdec_ctx.get(), in_vst->codecpar);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::DecodeFailed, "Failed to copy video decoder params: " + ff::err2str(ret),
                    ret);
            }
            vdec_ctx->thread_count = 0;
            ret = avcodec_open2(vdec_ctx.get(), vdec, nullptr);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::DecodeFailed, "Failed to open video decoder: " + ff::err2str(ret),
                    ret);
            }

            int out_w = 0;
            int out_h = 0;
            compute_output_dimensions(vdec_ctx->width, vdec_ctx->height, options.width,
                                      options.height, out_w, out_h);
            const double target_fps = options.fps > 0.0
                                          ? options.fps
                                          : (media.video->fps > 0.0 ? media.video->fps : 30.0);

            const int pass_mode = (!pass1_stats.empty()) ? 2 : 0;
            auto enc_res = open_video_encoder(plan.resolved_video_encoder, out_w, out_h, target_fps,
                                              options, plan, global_header, pass_mode, &pass1_stats);
            if (!enc_res) {
                return Result<ConversionStats>::fail(std::move(enc_res).error());
            }
            venc_ctx = std::move(enc_res).value();
            stats_in_guard.ctx = venc_ctx.get();

            VideoFilterConfig vfc;
            vfc.in_width = vdec_ctx->width;
            vfc.in_height = vdec_ctx->height;
            vfc.in_pix_fmt = vdec_ctx->pix_fmt;
            vfc.in_time_base = in_vst->time_base;
            vfc.in_sar = vdec_ctx->sample_aspect_ratio;
            vfc.out_width = out_w;
            vfc.out_height = out_h;
            vfc.out_fps = options.fps;
            vfc.out_pix_fmt = venc_ctx->pix_fmt;
            auto vf_res = vfilter.init(vfc);
            if (!vf_res) {
                return Result<ConversionStats>::fail(std::move(vf_res).error());
            }

            ret = avcodec_parameters_from_context(out_vst->codecpar, venc_ctx.get());
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::MuxFailed,
                    "Failed to copy video encoder params to stream: " + ff::err2str(ret), ret);
            }
            out_vst->time_base = venc_ctx->time_base;
            out_vst->avg_frame_rate = venc_ctx->framerate;
        }
    }

    // Audio state
    int in_aidx = -1;
    AVStream* in_ast = nullptr;
    AVStream* out_ast = nullptr;
    ff::CodecContextPtr adec_ctx;
    ff::CodecContextPtr aenc_ctx;
    AudioFilterGraph afilter;
    AudioFifoAdapter audio_fifo;
    bool allow_small_last_audio_frame = true;

    if (media.has_audio() && plan.audio_action != StreamAction::Drop) {
        in_aidx = media.audio->stream_index;
        in_ast = in_ctx->streams[in_aidx];
        out_ast = avformat_new_stream(out_ctx.get(), nullptr);
        if (!out_ast) {
            return Result<ConversionStats>::fail(ErrorCode::MuxFailed,
                                                 "Failed to create output audio stream");
        }

        if (plan.audio_action == StreamAction::Copy) {
            int ret = avcodec_parameters_copy(out_ast->codecpar, in_ast->codecpar);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::MuxFailed, "Failed to copy audio stream params: " + ff::err2str(ret),
                    ret);
            }
            out_ast->codecpar->codec_tag = 0;
            out_ast->time_base = in_ast->time_base;
        } else {
            const AVCodec* adec = avcodec_find_decoder(in_ast->codecpar->codec_id);
            if (!adec) {
                return Result<ConversionStats>::fail(ErrorCode::DecodeFailed,
                                                     "Audio decoder not found");
            }
            adec_ctx.reset(avcodec_alloc_context3(adec));
            int ret = avcodec_parameters_to_context(adec_ctx.get(), in_ast->codecpar);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::DecodeFailed, "Failed to copy audio decoder params: " + ff::err2str(ret),
                    ret);
            }
            ret = avcodec_open2(adec_ctx.get(), adec, nullptr);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::DecodeFailed, "Failed to open audio decoder: " + ff::err2str(ret),
                    ret);
            }
            if (adec_ctx->ch_layout.nb_channels <= 0) {
                av_channel_layout_default(&adec_ctx->ch_layout, 2);
            }

            const AVCodec* aenc =
                avcodec_find_encoder_by_name(plan.resolved_audio_encoder.c_str());
            if (!aenc) {
                return Result<ConversionStats>::fail(
                    ErrorCode::UnsupportedCodec,
                    "Audio encoder not found: " + plan.resolved_audio_encoder);
            }
            aenc_ctx.reset(avcodec_alloc_context3(aenc));
            if (!aenc_ctx) {
                return Result<ConversionStats>::fail(ErrorCode::EncodeFailed,
                                                     "Failed to allocate audio encoder context");
            }

            aenc_ctx->sample_fmt = choose_audio_sample_fmt(aenc, adec_ctx->sample_fmt);
            aenc_ctx->sample_rate =
                choose_audio_sample_rate(aenc, options.sample_rate, adec_ctx->sample_rate);
            choose_audio_channel_layout(aenc, options.channels, adec_ctx->ch_layout,
                                        aenc_ctx->ch_layout);
            aenc_ctx->time_base = AVRational{1, aenc_ctx->sample_rate};
            if (!is_lossless_audio(plan.resolved_audio_encoder)) {
                aenc_ctx->bit_rate = plan.planned_audio_bitrate_bps;
            }
            if (global_header) {
                aenc_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            }

            ret = avcodec_open2(aenc_ctx.get(), aenc, nullptr);
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::EncodeFailed,
                    "Failed to open audio encoder '" + plan.resolved_audio_encoder +
                        "': " + ff::err2str(ret),
                    ret);
            }

            allow_small_last_audio_frame =
                ((aenc->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE) != 0) ||
                ((aenc->capabilities & AV_CODEC_CAP_SMALL_LAST_FRAME) != 0) ||
                (aenc_ctx->frame_size <= 0);

            AudioFilterConfig afc;
            afc.in_sample_rate = adec_ctx->sample_rate;
            afc.in_sample_fmt = adec_ctx->sample_fmt;
            av_channel_layout_copy(&afc.in_ch_layout, &adec_ctx->ch_layout);
            afc.in_time_base = in_ast->time_base;
            afc.out_sample_rate = aenc_ctx->sample_rate;
            afc.out_sample_fmt = aenc_ctx->sample_fmt;
            av_channel_layout_copy(&afc.out_ch_layout, &aenc_ctx->ch_layout);
            afc.normalize_loudness = options.normalize_loudness;
            afc.target_lufs = options.target_lufs;

            auto af_res = afilter.init(afc);
            av_channel_layout_uninit(&afc.in_ch_layout);
            av_channel_layout_uninit(&afc.out_ch_layout);
            if (!af_res) {
                return Result<ConversionStats>::fail(std::move(af_res).error());
            }

            const int enc_frame_sz = aenc_ctx->frame_size > 0 ? aenc_ctx->frame_size : 1024;
            auto fifo_res = audio_fifo.init(aenc_ctx->sample_fmt, aenc_ctx->sample_rate,
                                            aenc_ctx->ch_layout, enc_frame_sz);
            if (!fifo_res) {
                return Result<ConversionStats>::fail(std::move(fifo_res).error());
            }

            ret = avcodec_parameters_from_context(out_ast->codecpar, aenc_ctx.get());
            if (ret < 0) {
                return Result<ConversionStats>::fail(
                    ErrorCode::MuxFailed,
                    "Failed to copy audio encoder params to stream: " + ff::err2str(ret), ret);
            }
            out_ast->time_base = aenc_ctx->time_base;
        }
    }

    // Apply metadata & optional cover art stream
    const auto merged_meta = MetadataHelper::merge_metadata(media, options);
    MetadataHelper::apply_metadata(out_ctx.get(), out_ast, merged_meta, plan.target_container);

    AVStream* cover_stream = nullptr;
    if (cover_opt.has_value()) {
        auto cs = MetadataHelper::add_cover_stream(out_ctx.get(), *cover_opt);
        if (!cs) {
            return Result<ConversionStats>::fail(std::move(cs).error());
        }
        cover_stream = cs.value();
    }

    auto io_res = ff::open_output_io(out_ctx.get(), staging_path);
    if (!io_res) {
        return Result<ConversionStats>::fail(std::move(io_res).error());
    }

    ff::DictionaryPtr mux_opts;
    if (plan.target_container == "mp4" || plan.target_container == "m4a" ||
        plan.target_container == "mov") {
        AVDictionary* raw_opts = nullptr;
        av_dict_set(&raw_opts, "movflags", "+faststart", 0);
        mux_opts.reset(raw_opts);
    }

    AVDictionary* opt_ptr = mux_opts.release();
    int ret = avformat_write_header(out_ctx.get(), &opt_ptr);
    mux_opts.reset(opt_ptr);
    if (ret < 0) {
        return Result<ConversionStats>::fail(
            ErrorCode::MuxFailed, "Failed to write output header: " + ff::err2str(ret), ret);
    }

    if (cover_opt.has_value() && cover_stream != nullptr) {
        auto cov_res = MetadataHelper::write_cover_packet(out_ctx.get(), cover_stream, *cover_opt);
        if (!cov_res) {
            return Result<ConversionStats>::fail(std::move(cov_res).error());
        }
    }

    // Trim & seeking setup
    const bool has_start = options.start_sec.has_value() && *options.start_sec > 0.0;
    const bool has_end = options.end_sec.has_value();
    const double start_sec = plan.effective_start_sec;
    const double end_sec = plan.effective_end_sec;
    const double total_sec =
        plan.effective_duration_sec > 0.0 ? plan.effective_duration_sec : media.duration_sec;

    if (has_start) {
        av_seek_frame(in_ctx.get(), -1, static_cast<std::int64_t>(start_sec * AV_TIME_BASE),
                      AVSEEK_FLAG_BACKWARD);
        if (vdec_ctx) avcodec_flush_buffers(vdec_ctx.get());
        if (adec_ctx) avcodec_flush_buffers(adec_ctx.get());
    }

    auto in_pkt = ff::make_packet();
    auto out_pkt = ff::make_packet();
    auto dec_frame = ff::make_frame();
    auto filt_frame = ff::make_frame();

    std::optional<std::int64_t> first_v_pts;
    std::int64_t last_venc_pts = AV_NOPTS_VALUE;
    std::int64_t last_vmux_dts = AV_NOPTS_VALUE;
    std::int64_t last_amux_dts = AV_NOPTS_VALUE;

    // Copy-stream timestamp normalization
    std::optional<std::int64_t> first_vcopy_dts;
    std::optional<std::int64_t> first_acopy_dts;
    bool vcopy_keyframe_seen = !has_start;

    bool video_reached_end = (in_vidx < 0);
    bool audio_reached_end = (in_aidx < 0);
    double max_processed_sec = 0.0;
    auto last_report = wall_start;

    auto report_progress = [&](double cur_sec) {
        if (cur_sec > max_processed_sec) {
            max_processed_sec = cur_sec;
        }
        if (!progress_cb) return;
        const auto now = std::chrono::steady_clock::now();
        if (now - last_report < std::chrono::milliseconds(100)) return;
        last_report = now;

        const double elapsed = std::chrono::duration<double>(now - wall_start).count();
        const double raw_ratio =
            total_sec > 0.0 ? std::clamp(max_processed_sec / total_sec, 0.0, 0.995) : 0.0;
        const double pct =
            (total_passes == 2) ? (45.0 + raw_ratio * 54.5) : (raw_ratio * 99.5);

        ProgressInfo prog;
        prog.current_pass = current_pass;
        prog.total_passes = total_passes;
        prog.processed_sec = max_processed_sec;
        prog.total_sec = total_sec;
        prog.percent = pct;
        prog.speed_x = elapsed > 0.01 ? (max_processed_sec / elapsed) : 0.0;
        prog.eta_sec = (prog.speed_x > 0.01 && total_sec > max_processed_sec)
                           ? ((total_sec - max_processed_sec) / prog.speed_x)
                           : 0.0;
        if (out_ctx->pb) {
            const auto pos = avio_tell(out_ctx->pb);
            if (pos > 0) prog.output_bytes = static_cast<std::uint64_t>(pos);
        }
        progress_cb(prog);
    };

    auto write_encoded_packets = [&](AVCodecContext* enc, AVStream* ost,
                                     std::int64_t& last_dts) -> Result<void> {
        while (true) {
            int r = avcodec_receive_packet(enc, out_pkt.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::EncodeFailed,
                                          "Encoder receive_packet error: " + ff::err2str(r), r);
            }
            out_pkt->stream_index = ost->index;
            av_packet_rescale_ts(out_pkt.get(), enc->time_base, ost->time_base);

            if (out_pkt->dts != AV_NOPTS_VALUE) {
                if (last_dts != AV_NOPTS_VALUE && out_pkt->dts <= last_dts) {
                    out_pkt->dts = last_dts + 1;
                    if (out_pkt->pts != AV_NOPTS_VALUE && out_pkt->pts < out_pkt->dts) {
                        out_pkt->pts = out_pkt->dts;
                    }
                }
                last_dts = out_pkt->dts;
            }
            if (out_pkt->pts != AV_NOPTS_VALUE) {
                report_progress(ff::ts_to_sec(out_pkt->pts, ost->time_base));
            }

            r = av_interleaved_write_frame(out_ctx.get(), out_pkt.get());
            av_packet_unref(out_pkt.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::MuxFailed,
                                          "Muxer write_frame error: " + ff::err2str(r), r);
            }
        }
    };

    auto pull_video_filtered = [&]() -> Result<void> {
        while (true) {
            int r = vfilter.pull_frame(filt_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Video filter pull error: " + ff::err2str(r), r);
            }
            std::int64_t pts = av_rescale_q(filt_frame->pts, vfilter.output_time_base(),
                                            venc_ctx->time_base);
            if (last_venc_pts != AV_NOPTS_VALUE && pts <= last_venc_pts) {
                pts = last_venc_pts + 1;
            }
            last_venc_pts = pts;
            filt_frame->pts = pts;
            filt_frame->pict_type = AV_PICTURE_TYPE_NONE;

            r = avcodec_send_frame(venc_ctx.get(), filt_frame.get());
            av_frame_unref(filt_frame.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::EncodeFailed,
                                          "Video send_frame error: " + ff::err2str(r), r);
            }
            auto wr = write_encoded_packets(venc_ctx.get(), out_vst, last_vmux_dts);
            if (!wr) return wr;
        }
    };

    auto drain_video_decoder = [&]() -> Result<void> {
        while (true) {
            int r = avcodec_receive_frame(vdec_ctx.get(), dec_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::DecodeFailed,
                                          "Video decode error: " + ff::err2str(r), r);
            }
            const std::int64_t pts = dec_frame->best_effort_timestamp;
            const double sec =
                (pts != AV_NOPTS_VALUE) ? ff::ts_to_sec(pts, in_vst->time_base) : 0.0;

            if (has_start && pts != AV_NOPTS_VALUE && sec < start_sec - 0.005) {
                av_frame_unref(dec_frame.get());
                continue;
            }
            if (has_end && pts != AV_NOPTS_VALUE && sec > end_sec + 0.005) {
                av_frame_unref(dec_frame.get());
                video_reached_end = true;
                return Result<void>::ok();
            }

            if (!first_v_pts.has_value()) {
                first_v_pts = (pts != AV_NOPTS_VALUE) ? pts : 0;
            }
            dec_frame->pts =
                (pts != AV_NOPTS_VALUE) ? std::max<std::int64_t>(0, pts - *first_v_pts) : 0;

            r = vfilter.push_frame(dec_frame.get());
            av_frame_unref(dec_frame.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Video filter push error: " + ff::err2str(r), r);
            }
            auto pr = pull_video_filtered();
            if (!pr) return pr;
        }
    };

    auto encode_audio_fifo = [&](bool flushing) -> Result<void> {
        while (audio_fifo.has_frame(flushing)) {
            auto f_res = audio_fifo.pop(flushing, allow_small_last_audio_frame);
            if (!f_res) {
                return Result<void>::fail(std::move(f_res).error());
            }
            auto aframe = std::move(f_res).value();
            int r = avcodec_send_frame(aenc_ctx.get(), aframe.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::EncodeFailed,
                                          "Audio send_frame error: " + ff::err2str(r), r);
            }
            auto wr = write_encoded_packets(aenc_ctx.get(), out_ast, last_amux_dts);
            if (!wr) return wr;
        }
        return Result<void>::ok();
    };

    auto pull_audio_filtered = [&]() -> Result<void> {
        while (true) {
            int r = afilter.pull_frame(filt_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Audio filter pull error: " + ff::err2str(r), r);
            }
            auto pr = audio_fifo.push(filt_frame.get());
            av_frame_unref(filt_frame.get());
            if (!pr) return pr;
            auto er = encode_audio_fifo(false);
            if (!er) return er;
        }
    };

    auto drain_audio_decoder = [&]() -> Result<void> {
        while (true) {
            int r = avcodec_receive_frame(adec_ctx.get(), dec_frame.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) {
                return Result<void>::ok();
            }
            if (r < 0) {
                return Result<void>::fail(ErrorCode::DecodeFailed,
                                          "Audio decode error: " + ff::err2str(r), r);
            }
            const std::int64_t pts = dec_frame->best_effort_timestamp;
            const double sec =
                (pts != AV_NOPTS_VALUE) ? ff::ts_to_sec(pts, in_ast->time_base) : 0.0;
            const double frame_dur =
                adec_ctx->sample_rate > 0
                    ? static_cast<double>(dec_frame->nb_samples) /
                          static_cast<double>(adec_ctx->sample_rate)
                    : 0.0;

            if (has_start && pts != AV_NOPTS_VALUE && (sec + frame_dur) < start_sec - 0.005) {
                av_frame_unref(dec_frame.get());
                continue;
            }
            if (has_end && pts != AV_NOPTS_VALUE && sec >= end_sec) {
                av_frame_unref(dec_frame.get());
                audio_reached_end = true;
                return Result<void>::ok();
            }

            r = afilter.push_frame(dec_frame.get());
            av_frame_unref(dec_frame.get());
            if (r < 0) {
                return Result<void>::fail(ErrorCode::FilterFailed,
                                          "Audio filter push error: " + ff::err2str(r), r);
            }
            auto pr = pull_audio_filtered();
            if (!pr) return pr;
        }
    };

    auto remux_copy_packet = [&](AVPacket* pkt,
                                 AVStream* ist,
                                 AVStream* ost,
                                 std::optional<std::int64_t>& first_dts,
                                 std::int64_t& last_dts,
                                 bool is_video) -> Result<void> {
        const std::int64_t ref_ts = (pkt->pts != AV_NOPTS_VALUE) ? pkt->pts : pkt->dts;
        const double sec = (ref_ts != AV_NOPTS_VALUE) ? ff::ts_to_sec(ref_ts, ist->time_base) : 0.0;
        if (is_video && !vcopy_keyframe_seen) {
            if ((pkt->flags & AV_PKT_FLAG_KEY) == 0) {
                return Result<void>::ok();
            }
            vcopy_keyframe_seen = true;
        }
        if (has_start && !is_video && ref_ts != AV_NOPTS_VALUE && sec < start_sec - 0.02) {
            return Result<void>::ok();
        }
        if (has_end && ref_ts != AV_NOPTS_VALUE && sec > end_sec + 0.05) {
            if (is_video) video_reached_end = true;
            else audio_reached_end = true;
            return Result<void>::ok();
        }

        pkt->stream_index = ost->index;
        pkt->pos = -1;
        av_packet_rescale_ts(pkt, ist->time_base, ost->time_base);

        const std::int64_t cur_dts = (pkt->dts != AV_NOPTS_VALUE) ? pkt->dts : pkt->pts;
        if (cur_dts != AV_NOPTS_VALUE) {
            if (!first_dts.has_value()) first_dts = cur_dts;
            if (pkt->dts != AV_NOPTS_VALUE) pkt->dts = std::max<std::int64_t>(0, pkt->dts - *first_dts);
            if (pkt->pts != AV_NOPTS_VALUE) pkt->pts = std::max<std::int64_t>(0, pkt->pts - *first_dts);
            if (pkt->dts != AV_NOPTS_VALUE && last_dts != AV_NOPTS_VALUE && pkt->dts <= last_dts) {
                pkt->dts = last_dts + 1;
            }
            if (pkt->pts != AV_NOPTS_VALUE && pkt->dts != AV_NOPTS_VALUE && pkt->pts < pkt->dts) {
                pkt->pts = pkt->dts;
            }
            if (pkt->dts != AV_NOPTS_VALUE) last_dts = pkt->dts;
        }
        if (pkt->pts != AV_NOPTS_VALUE) {
            report_progress(ff::ts_to_sec(pkt->pts, ost->time_base));
        }

        int r = av_interleaved_write_frame(out_ctx.get(), pkt);
        if (r < 0) {
            return Result<void>::fail(ErrorCode::MuxFailed,
                                      "Hybrid copy write_frame error: " + ff::err2str(r), r);
        }
        return Result<void>::ok();
    };

    // Main demux/process loop
    while (!(video_reached_end && audio_reached_end)) {
        if (stop_token.stop_requested()) {
            return Result<ConversionStats>::fail(ErrorCode::Canceled, "Transcode canceled by user");
        }

        ret = av_read_frame(in_ctx.get(), in_pkt.get());
        if (ret == AVERROR_EOF) {
            break;
        }
        if (ret < 0) {
            return Result<ConversionStats>::fail(
                ErrorCode::DecodeFailed, "Error reading packet: " + ff::err2str(ret), ret);
        }

        if (in_pkt->stream_index == in_vidx && !video_reached_end) {
            if (plan.video_action == StreamAction::Copy) {
                auto cr = remux_copy_packet(in_pkt.get(), in_vst, out_vst, first_vcopy_dts,
                                            last_vmux_dts, true);
                av_packet_unref(in_pkt.get());
                if (!cr) return Result<ConversionStats>::fail(std::move(cr).error());
            } else {
                ret = avcodec_send_packet(vdec_ctx.get(), in_pkt.get());
                av_packet_unref(in_pkt.get());
                if (ret < 0 && ret != AVERROR(EAGAIN)) {
                    return Result<ConversionStats>::fail(
                        ErrorCode::DecodeFailed, "Video send_packet error: " + ff::err2str(ret),
                        ret);
                }
                auto dr = drain_video_decoder();
                if (!dr) return Result<ConversionStats>::fail(std::move(dr).error());
            }
        } else if (in_pkt->stream_index == in_aidx && !audio_reached_end) {
            if (plan.audio_action == StreamAction::Copy) {
                auto cr = remux_copy_packet(in_pkt.get(), in_ast, out_ast, first_acopy_dts,
                                            last_amux_dts, false);
                av_packet_unref(in_pkt.get());
                if (!cr) return Result<ConversionStats>::fail(std::move(cr).error());
            } else {
                ret = avcodec_send_packet(adec_ctx.get(), in_pkt.get());
                av_packet_unref(in_pkt.get());
                if (ret < 0 && ret != AVERROR(EAGAIN)) {
                    return Result<ConversionStats>::fail(
                        ErrorCode::DecodeFailed, "Audio send_packet error: " + ff::err2str(ret),
                        ret);
                }
                auto dr = drain_audio_decoder();
                if (!dr) return Result<ConversionStats>::fail(std::move(dr).error());
            }
        } else {
            av_packet_unref(in_pkt.get());
        }
    }

    // Complete ordered flush chain
    if (vdec_ctx && venc_ctx) {
        avcodec_send_packet(vdec_ctx.get(), nullptr);
        if (auto r = drain_video_decoder(); !r) return Result<ConversionStats>::fail(std::move(r).error());
        if (int fr = vfilter.push_frame(nullptr); fr < 0) {
            return Result<ConversionStats>::fail(ErrorCode::FilterFailed,
                                                 "Video filter flush error: " + ff::err2str(fr), fr);
        }
        if (auto r = pull_video_filtered(); !r) return Result<ConversionStats>::fail(std::move(r).error());
        avcodec_send_frame(venc_ctx.get(), nullptr);
        if (auto r = write_encoded_packets(venc_ctx.get(), out_vst, last_vmux_dts); !r) {
            return Result<ConversionStats>::fail(std::move(r).error());
        }
    }

    if (adec_ctx && aenc_ctx) {
        avcodec_send_packet(adec_ctx.get(), nullptr);
        if (auto r = drain_audio_decoder(); !r) return Result<ConversionStats>::fail(std::move(r).error());
        if (int fr = afilter.push_frame(nullptr); fr < 0) {
            return Result<ConversionStats>::fail(ErrorCode::FilterFailed,
                                                 "Audio filter flush error: " + ff::err2str(fr), fr);
        }
        if (auto r = pull_audio_filtered(); !r) return Result<ConversionStats>::fail(std::move(r).error());
        if (auto r = encode_audio_fifo(true); !r) return Result<ConversionStats>::fail(std::move(r).error());
        avcodec_send_frame(aenc_ctx.get(), nullptr);
        if (auto r = write_encoded_packets(aenc_ctx.get(), out_ast, last_amux_dts); !r) {
            return Result<ConversionStats>::fail(std::move(r).error());
        }
    }

    ret = av_write_trailer(out_ctx.get());
    if (ret < 0) {
        return Result<ConversionStats>::fail(
            ErrorCode::MuxFailed, "Failed to write output trailer: " + ff::err2str(ret), ret);
    }

    // Close handles before atomic commit
    stats_in_guard.ctx = nullptr;
    if (venc_ctx) venc_ctx->stats_in = nullptr;
    out_ctx.reset();
    in_ctx.reset();

    if (output_path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(output_path.parent_path(), ec);
    }
    std::error_code rename_ec;
    std::filesystem::rename(staging_path, output_path, rename_ec);
    if (rename_ec) {
        std::error_code copy_ec;
        std::filesystem::copy_file(staging_path, output_path,
                                   std::filesystem::copy_options::overwrite_existing, copy_ec);
        std::filesystem::remove(staging_path, rename_ec);
        if (copy_ec) {
            return Result<ConversionStats>::fail(
                ErrorCode::IoError, "Failed to commit output file: " + copy_ec.message());
        }
    }
    staging_guard.committed = true;

    std::error_code sz_ec;
    const auto out_bytes = std::filesystem::file_size(output_path, sz_ec);
    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - wall_start).count();

    if (progress_cb) {
        ProgressInfo done;
        done.current_pass = total_passes;
        done.total_passes = total_passes;
        done.percent = 100.0;
        done.processed_sec = total_sec > 0.0 ? total_sec : max_processed_sec;
        done.total_sec = done.processed_sec;
        done.speed_x = elapsed > 0.001 ? (done.processed_sec / elapsed) : 0.0;
        done.eta_sec = 0.0;
        done.output_bytes = out_bytes;
        progress_cb(done);
    }

    ConversionStats stats;
    stats.output_path = output_path;
    stats.input_bytes = media.file_size_bytes;
    stats.output_bytes = out_bytes;
    stats.elapsed_sec = elapsed;
    stats.output_duration_sec = max_processed_sec;
    stats.was_remux = false;
    stats.summary = plan.summary;
    return Result<ConversionStats>::ok(std::move(stats));
}

}  // namespace f2o
