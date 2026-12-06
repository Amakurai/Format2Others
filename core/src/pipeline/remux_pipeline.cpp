#include "f2o/pipeline/remux_pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <unordered_map>

#include "f2o/ffmpeg/ffmpeg_raii.hpp"
#include "f2o/media/cover_extractor.hpp"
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

}  // namespace

Result<ConversionStats> RemuxPipeline::run(const MediaInfo& media,
                                           const std::filesystem::path& output_path,
                                           const TranscodeOptions& options,
                                           const ExecutionPlan& plan,
                                           std::stop_token stop_token,
                                           const ProgressCallback& progress_cb) {
    const auto wall_start = std::chrono::steady_clock::now();

    if (stop_token.stop_requested()) {
        return Result<ConversionStats>::fail(ErrorCode::Canceled, "Task canceled before start");
    }

    // Resolve cover art before opening output muxer
    auto cover_res = CoverExtractor::resolve_cover(media, options, plan);
    if (!cover_res) {
        return Result<ConversionStats>::fail(std::move(cover_res).error());
    }
    const auto cover_opt = std::move(cover_res).value();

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

    // Map selected source streams -> destination stream indices
    std::unordered_map<int, int> stream_map;
    AVStream* out_audio_stream = nullptr;

    auto map_stream = [&](int in_index) -> Result<AVStream*> {
        AVStream* in_st = in_ctx->streams[in_index];
        AVStream* out_st = avformat_new_stream(out_ctx.get(), nullptr);
        if (!out_st) {
            return Result<AVStream*>::fail(ErrorCode::RemuxFailed,
                                           "Failed to allocate output stream");
        }
        int ret = avcodec_parameters_copy(out_st->codecpar, in_st->codecpar);
        if (ret < 0) {
            return Result<AVStream*>::fail(ErrorCode::RemuxFailed,
                                           "Failed to copy stream parameters: " + ff::err2str(ret),
                                           ret);
        }
        // Clear codec_tag so target muxer assigns a container-compliant tag
        out_st->codecpar->codec_tag = 0;
        out_st->time_base = in_st->time_base;
        stream_map[in_index] = out_st->index;
        return Result<AVStream*>::ok(out_st);
    };

    if (plan.video_action == StreamAction::Copy && media.has_video()) {
        auto r = map_stream(media.video->stream_index);
        if (!r) return Result<ConversionStats>::fail(std::move(r).error());
    }
    if (plan.audio_action == StreamAction::Copy && media.has_audio()) {
        auto r = map_stream(media.audio->stream_index);
        if (!r) return Result<ConversionStats>::fail(std::move(r).error());
        out_audio_stream = r.value();
    }

    if (stream_map.empty()) {
        return Result<ConversionStats>::fail(ErrorCode::RemuxFailed,
                                             "No streams selected for remux");
    }

    // Apply merged metadata
    const auto merged_meta = MetadataHelper::merge_metadata(media, options);
    MetadataHelper::apply_metadata(out_ctx.get(), out_audio_stream, merged_meta,
                                   plan.target_container);

    // Optional cover art stream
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

    // Enable faststart for MP4/M4A/MOV
    ff::DictionaryPtr mux_opts;
    if (plan.target_container == "mp4" || plan.target_container == "m4a" ||
        plan.target_container == "mov") {
        AVDictionary* raw_opts = nullptr;
        av_dict_set(&raw_opts, "movflags", "+faststart", 0);
        mux_opts.reset(raw_opts);
    }

    AVDictionary* opts_ptr = mux_opts.release();
    int ret = avformat_write_header(out_ctx.get(), &opts_ptr);
    mux_opts.reset(opts_ptr);
    if (ret < 0) {
        return Result<ConversionStats>::fail(
            ErrorCode::MuxFailed, "Failed to write output header: " + ff::err2str(ret), ret);
    }

    if (cover_opt.has_value() && cover_stream != nullptr) {
        auto cov_write = MetadataHelper::write_cover_packet(out_ctx.get(), cover_stream, *cover_opt);
        if (!cov_write) {
            return Result<ConversionStats>::fail(std::move(cov_write).error());
        }
    }

    // Seek if start trim is requested
    const bool has_start_trim = options.start_sec.has_value() && *options.start_sec > 0.0;
    const bool has_end_trim = options.end_sec.has_value();
    const double start_sec = plan.effective_start_sec;
    const double end_sec = plan.effective_end_sec;

    if (has_start_trim) {
        const auto seek_target = static_cast<std::int64_t>(start_sec * AV_TIME_BASE);
        av_seek_frame(in_ctx.get(), -1, seek_target, AVSEEK_FLAG_BACKWARD);
    }

    // Per-stream PTS offset and monotonic DTS guard
    std::unordered_map<int, std::int64_t> first_dts_out;
    std::unordered_map<int, std::int64_t> last_dts_out;
    bool video_keyframe_seen = (plan.video_action != StreamAction::Copy) || !has_start_trim;

    auto pkt = ff::make_packet();
    auto last_report = wall_start;
    double max_processed_sec = 0.0;
    const double total_sec = plan.effective_duration_sec > 0.0 ? plan.effective_duration_sec
                                                               : media.duration_sec;

    while (true) {
        if (stop_token.stop_requested()) {
            return Result<ConversionStats>::fail(ErrorCode::Canceled, "Remux canceled by user");
        }

        ret = av_read_frame(in_ctx.get(), pkt.get());
        if (ret == AVERROR_EOF) {
            break;
        }
        if (ret < 0) {
            return Result<ConversionStats>::fail(
                ErrorCode::RemuxFailed, "Error reading input packet: " + ff::err2str(ret), ret);
        }

        auto it = stream_map.find(pkt->stream_index);
        if (it == stream_map.end()) {
            av_packet_unref(pkt.get());
            continue;
        }

        const int in_idx = pkt->stream_index;
        const int out_idx = it->second;
        AVStream* in_st = in_ctx->streams[in_idx];
        AVStream* out_st = out_ctx->streams[out_idx];

        const std::int64_t ref_ts =
            (pkt->pts != AV_NOPTS_VALUE) ? pkt->pts : pkt->dts;
        const double pkt_sec =
            (ref_ts != AV_NOPTS_VALUE) ? ff::ts_to_sec(ref_ts, in_st->time_base) : 0.0;

        // Ensure remuxed video after a seek starts cleanly on a keyframe
        if (!video_keyframe_seen && media.has_video() && in_idx == media.video->stream_index) {
            if ((pkt->flags & AV_PKT_FLAG_KEY) == 0) {
                av_packet_unref(pkt.get());
                continue;
            }
            video_keyframe_seen = true;
        }

        if (has_end_trim && ref_ts != AV_NOPTS_VALUE && pkt_sec > end_sec + 0.05) {
            av_packet_unref(pkt.get());
            // Keep looping briefly in case other streams have trailing packets before end_sec
            if (pkt_sec > end_sec + 1.0) {
                break;
            }
            continue;
        }

        // For pure audio remux with start trim, drop packets strictly before start_sec
        if (has_start_trim && plan.video_action == StreamAction::Drop &&
            ref_ts != AV_NOPTS_VALUE && pkt_sec < start_sec - 0.02) {
            av_packet_unref(pkt.get());
            continue;
        }

        pkt->stream_index = out_idx;
        pkt->pos = -1;
        av_packet_rescale_ts(pkt.get(), in_st->time_base, out_st->time_base);

        // Normalize timestamps to start at 0
        const std::int64_t cur_dts = (pkt->dts != AV_NOPTS_VALUE) ? pkt->dts : pkt->pts;
        if (cur_dts != AV_NOPTS_VALUE) {
            auto [fit, inserted] = first_dts_out.emplace(out_idx, cur_dts);
            const std::int64_t offset = fit->second;
            if (pkt->dts != AV_NOPTS_VALUE) {
                pkt->dts -= offset;
            }
            if (pkt->pts != AV_NOPTS_VALUE) {
                pkt->pts -= offset;
            }
            if (pkt->dts != AV_NOPTS_VALUE && pkt->dts < 0) {
                pkt->dts = 0;
            }
            if (pkt->pts != AV_NOPTS_VALUE && pkt->dts != AV_NOPTS_VALUE && pkt->pts < pkt->dts) {
                pkt->pts = pkt->dts;
            }
            auto lit = last_dts_out.find(out_idx);
            if (lit != last_dts_out.end() && pkt->dts != AV_NOPTS_VALUE && pkt->dts <= lit->second) {
                pkt->dts = lit->second + 1;
                if (pkt->pts != AV_NOPTS_VALUE && pkt->pts < pkt->dts) {
                    pkt->pts = pkt->dts;
                }
            }
            if (pkt->dts != AV_NOPTS_VALUE) {
                last_dts_out[out_idx] = pkt->dts;
            }
        }

        const double rel_sec =
            (pkt->pts != AV_NOPTS_VALUE) ? ff::ts_to_sec(pkt->pts, out_st->time_base) : 0.0;
        if (rel_sec > max_processed_sec) {
            max_processed_sec = rel_sec;
        }

        ret = av_interleaved_write_frame(out_ctx.get(), pkt.get());
        av_packet_unref(pkt.get());
        if (ret < 0) {
            return Result<ConversionStats>::fail(
                ErrorCode::MuxFailed, "Failed to write remuxed packet: " + ff::err2str(ret), ret);
        }

        if (progress_cb) {
            const auto now = std::chrono::steady_clock::now();
            if (now - last_report >= std::chrono::milliseconds(100)) {
                last_report = now;
                const double elapsed =
                    std::chrono::duration<double>(now - wall_start).count();
                ProgressInfo prog;
                prog.processed_sec = max_processed_sec;
                prog.total_sec = total_sec;
                prog.percent = total_sec > 0.0
                                   ? std::clamp((max_processed_sec / total_sec) * 100.0, 0.0, 99.5)
                                   : 0.0;
                prog.speed_x = elapsed > 0.01 ? (max_processed_sec / elapsed) : 0.0;
                prog.eta_sec = (prog.speed_x > 0.01 && total_sec > max_processed_sec)
                                   ? ((total_sec - max_processed_sec) / prog.speed_x)
                                   : 0.0;
                if (out_ctx->pb) {
                    const auto pos = avio_tell(out_ctx->pb);
                    if (pos > 0) prog.output_bytes = static_cast<std::uint64_t>(pos);
                }
                progress_cb(prog);
            }
        }
    }

    ret = av_write_trailer(out_ctx.get());
    if (ret < 0) {
        return Result<ConversionStats>::fail(
            ErrorCode::MuxFailed, "Failed to write output trailer: " + ff::err2str(ret), ret);
    }

    // Close output context before atomic rename
    out_ctx.reset();
    in_ctx.reset();

    if (output_path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(output_path.parent_path(), ec);
    }
    std::error_code rename_ec;
    std::filesystem::rename(staging_path, output_path, rename_ec);
    if (rename_ec) {
        // Fallback copy+remove if across mount points
        std::error_code copy_ec;
        std::filesystem::copy_file(staging_path, output_path,
                                   std::filesystem::copy_options::overwrite_existing, copy_ec);
        std::filesystem::remove(staging_path, rename_ec);
        if (copy_ec) {
            return Result<ConversionStats>::fail(
                ErrorCode::IoError, "Failed to finalize output file: " + copy_ec.message());
        }
    }
    staging_guard.committed = true;

    std::error_code sz_ec;
    const auto out_bytes = std::filesystem::file_size(output_path, sz_ec);
    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - wall_start).count();

    if (progress_cb) {
        ProgressInfo done;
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
    stats.was_remux = true;
    stats.summary = plan.summary;
    return Result<ConversionStats>::ok(std::move(stats));
}

}  // namespace f2o
