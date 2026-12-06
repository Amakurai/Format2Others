#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/channel_layout.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libavutil/log.h>
#include <libavutil/mathematics.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include "f2o/common/result.hpp"

namespace f2o::ff {

struct InputFormatDeleter {
    void operator()(AVFormatContext* ctx) const noexcept {
        if (ctx != nullptr) {
            avformat_close_input(&ctx);
        }
    }
};

struct OutputFormatDeleter {
    void operator()(AVFormatContext* ctx) const noexcept {
        if (ctx == nullptr) {
            return;
        }
        if (ctx->pb != nullptr && ctx->oformat != nullptr &&
            (ctx->oformat->flags & AVFMT_NOFILE) == 0) {
            avio_closep(&ctx->pb);
        }
        avformat_free_context(ctx);
    }
};

struct CodecContextDeleter {
    void operator()(AVCodecContext* ctx) const noexcept {
        if (ctx != nullptr) {
            avcodec_free_context(&ctx);
        }
    }
};

struct FrameDeleter {
    void operator()(AVFrame* frame) const noexcept {
        if (frame != nullptr) {
            av_frame_free(&frame);
        }
    }
};

struct PacketDeleter {
    void operator()(AVPacket* pkt) const noexcept {
        if (pkt != nullptr) {
            av_packet_free(&pkt);
        }
    }
};

struct SwsContextDeleter {
    void operator()(SwsContext* ctx) const noexcept {
        if (ctx != nullptr) {
            sws_freeContext(ctx);
        }
    }
};

struct SwrContextDeleter {
    void operator()(SwrContext* ctx) const noexcept {
        if (ctx != nullptr) {
            swr_free(&ctx);
        }
    }
};

struct FilterGraphDeleter {
    void operator()(AVFilterGraph* graph) const noexcept {
        if (graph != nullptr) {
            avfilter_graph_free(&graph);
        }
    }
};

struct FilterInOutDeleter {
    void operator()(AVFilterInOut* inout) const noexcept {
        if (inout != nullptr) {
            avfilter_inout_free(&inout);
        }
    }
};

struct AudioFifoDeleter {
    void operator()(AVAudioFifo* fifo) const noexcept {
        if (fifo != nullptr) {
            av_audio_fifo_free(fifo);
        }
    }
};

struct DictionaryDeleter {
    void operator()(AVDictionary* dict) const noexcept {
        if (dict != nullptr) {
            av_dict_free(&dict);
        }
    }
};

using InputFormatPtr = std::unique_ptr<AVFormatContext, InputFormatDeleter>;
using OutputFormatPtr = std::unique_ptr<AVFormatContext, OutputFormatDeleter>;
using CodecContextPtr = std::unique_ptr<AVCodecContext, CodecContextDeleter>;
using FramePtr = std::unique_ptr<AVFrame, FrameDeleter>;
using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;
using SwsContextPtr = std::unique_ptr<SwsContext, SwsContextDeleter>;
using SwrContextPtr = std::unique_ptr<SwrContext, SwrContextDeleter>;
using FilterGraphPtr = std::unique_ptr<AVFilterGraph, FilterGraphDeleter>;
using FilterInOutPtr = std::unique_ptr<AVFilterInOut, FilterInOutDeleter>;
using AudioFifoPtr = std::unique_ptr<AVAudioFifo, AudioFifoDeleter>;
using DictionaryPtr = std::unique_ptr<AVDictionary, DictionaryDeleter>;

/// Thread-safe, C++20-clean replacement for FFmpeg's C99 av_err2str macro.
[[nodiscard]] std::string err2str(int errnum);

/// Configure global FFmpeg log verbosity (default: AV_LOG_ERROR to avoid noisy console output).
void init_ffmpeg_logging(int level = AV_LOG_ERROR);

[[nodiscard]] FramePtr make_frame();
[[nodiscard]] PacketPtr make_packet();

[[nodiscard]] Result<InputFormatPtr> open_input(const std::filesystem::path& path);
[[nodiscard]] Result<OutputFormatPtr> alloc_output(const std::filesystem::path& path,
                                                   const std::string& format_name = "");
[[nodiscard]] Result<void> open_output_io(AVFormatContext* out_ctx,
                                          const std::filesystem::path& path);

[[nodiscard]] inline double ts_to_sec(std::int64_t ts, AVRational tb) noexcept {
    if (ts == AV_NOPTS_VALUE || tb.den == 0) {
        return 0.0;
    }
    return static_cast<double>(ts) * av_q2d(tb);
}

[[nodiscard]] inline std::int64_t sec_to_ts(double sec, AVRational tb) noexcept {
    if (tb.num == 0) {
        return 0;
    }
    return static_cast<std::int64_t>(sec * static_cast<double>(tb.den) /
                                     static_cast<double>(tb.num));
}

}  // namespace f2o::ff
