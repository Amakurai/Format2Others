#include "f2o/pipeline/filter_graph.hpp"

#include <algorithm>
#include <array>
#include <iomanip>
#include <sstream>

namespace f2o {

namespace {

int round_even_positive(int v) {
    v = std::max(2, v);
    return (v / 2) * 2;
}

std::string layout_to_string(const AVChannelLayout& layout) {
    std::array<char, 64> buf{};
    if (av_channel_layout_describe(&layout, buf.data(), buf.size()) >= 0) {
        return std::string(buf.data());
    }
    return layout.nb_channels == 1 ? "mono" : "stereo";
}

}  // namespace

Result<void> VideoFilterGraph::init(const VideoFilterConfig& cfg) {
    graph_.reset(avfilter_graph_alloc());
    if (!graph_) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Failed to allocate video filter graph");
    }

    const AVFilter* buffer_src = avfilter_get_by_name("buffer");
    const AVFilter* buffer_sink = avfilter_get_by_name("buffersink");
    if (!buffer_src || !buffer_sink) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "FFmpeg video buffer/buffersink filters unavailable");
    }

    const AVRational sar = (cfg.in_sar.num > 0 && cfg.in_sar.den > 0) ? cfg.in_sar : AVRational{1, 1};
    std::ostringstream src_args;
    src_args << "video_size=" << cfg.in_width << "x" << cfg.in_height
             << ":pix_fmt=" << static_cast<int>(cfg.in_pix_fmt)
             << ":time_base=" << cfg.in_time_base.num << "/" << cfg.in_time_base.den
             << ":pixel_aspect=" << sar.num << "/" << sar.den;

    int ret = avfilter_graph_create_filter(&src_ctx_, buffer_src, "in", src_args.str().c_str(),
                                           nullptr, graph_.get());
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to create video buffer source: " + ff::err2str(ret), ret);
    }

    ret = avfilter_graph_create_filter(&sink_ctx_, buffer_sink, "out", nullptr, nullptr,
                                       graph_.get());
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to create video buffer sink: " + ff::err2str(ret), ret);
    }

    // Build filter chain description
    std::ostringstream chain;
    bool need_comma = false;
    auto append_filter = [&](const std::string& f) {
        if (need_comma) chain << ",";
        chain << f;
        need_comma = true;
    };

    if (cfg.out_width > 0 || cfg.out_height > 0) {
        std::ostringstream sc;
        sc << "scale=";
        if (cfg.out_width > 0 && cfg.out_height > 0) {
            sc << round_even_positive(cfg.out_width) << ":" << round_even_positive(cfg.out_height);
        } else if (cfg.out_width > 0) {
            sc << round_even_positive(cfg.out_width) << ":-2";
        } else {
            sc << "-2:" << round_even_positive(cfg.out_height);
        }
        sc << ":flags=lanczos";
        append_filter(sc.str());
    }

    if (cfg.out_fps > 0.0) {
        std::ostringstream fps_spec;
        fps_spec << "fps=" << std::fixed << std::setprecision(3) << cfg.out_fps;
        append_filter(fps_spec.str());
    }

    const char* pix_name = av_get_pix_fmt_name(cfg.out_pix_fmt);
    if (pix_name != nullptr) {
        append_filter(std::string("format=pix_fmts=") + pix_name);
    } else {
        append_filter("null");
    }

    ff::FilterInOutPtr outputs(avfilter_inout_alloc());
    ff::FilterInOutPtr inputs(avfilter_inout_alloc());
    if (!outputs || !inputs) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Failed to allocate filter inouts");
    }

    outputs->name = av_strdup("in");
    outputs->filter_ctx = src_ctx_;
    outputs->pad_idx = 0;
    outputs->next = nullptr;

    inputs->name = av_strdup("out");
    inputs->filter_ctx = sink_ctx_;
    inputs->pad_idx = 0;
    inputs->next = nullptr;

    AVFilterInOut* raw_inputs = inputs.release();
    AVFilterInOut* raw_outputs = outputs.release();
    ret = avfilter_graph_parse_ptr(graph_.get(), chain.str().c_str(), &raw_inputs, &raw_outputs,
                                   nullptr);
    avfilter_inout_free(&raw_inputs);
    avfilter_inout_free(&raw_outputs);
    if (ret < 0) {
        return Result<void>::fail(
            ErrorCode::FilterFailed,
            "Failed to parse video filter graph '" + chain.str() + "': " + ff::err2str(ret), ret);
    }

    ret = avfilter_graph_config(graph_.get(), nullptr);
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to configure video filter graph: " + ff::err2str(ret),
                                  ret);
    }
    return Result<void>::ok();
}

int VideoFilterGraph::push_frame(AVFrame* frame) {
    return av_buffersrc_add_frame_flags(src_ctx_, frame, AV_BUFFERSRC_FLAG_KEEP_REF);
}

int VideoFilterGraph::pull_frame(AVFrame* out_frame) {
    return av_buffersink_get_frame(sink_ctx_, out_frame);
}

AVRational VideoFilterGraph::output_time_base() const noexcept {
    return sink_ctx_ ? av_buffersink_get_time_base(sink_ctx_) : AVRational{1, 1000};
}

// ------------------------- AudioFilterGraph -------------------------

Result<void> AudioFilterGraph::init(const AudioFilterConfig& cfg) {
    graph_.reset(avfilter_graph_alloc());
    if (!graph_) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Failed to allocate audio filter graph");
    }

    const AVFilter* abuffer = avfilter_get_by_name("abuffer");
    const AVFilter* abuffersink = avfilter_get_by_name("abuffersink");
    if (!abuffer || !abuffersink) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "FFmpeg abuffer/abuffersink filters unavailable");
    }

    const char* in_fmt_name = av_get_sample_fmt_name(cfg.in_sample_fmt);
    if (!in_fmt_name) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Invalid input audio sample format");
    }

    std::ostringstream src_args;
    src_args << "time_base=" << cfg.in_time_base.num << "/" << cfg.in_time_base.den
             << ":sample_rate=" << cfg.in_sample_rate
             << ":sample_fmt=" << in_fmt_name
             << ":channel_layout=" << layout_to_string(cfg.in_ch_layout);

    int ret = avfilter_graph_create_filter(&src_ctx_, abuffer, "in", src_args.str().c_str(),
                                           nullptr, graph_.get());
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to create audio buffer source: " + ff::err2str(ret), ret);
    }

    ret = avfilter_graph_create_filter(&sink_ctx_, abuffersink, "out", nullptr, nullptr,
                                       graph_.get());
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to create audio buffer sink: " + ff::err2str(ret), ret);
    }

    std::ostringstream chain;
    bool need_comma = false;
    auto append_filter = [&](const std::string& f) {
        if (need_comma) chain << ",";
        chain << f;
        need_comma = true;
    };

    if (cfg.normalize_loudness) {
        std::ostringstream ln;
        ln << "loudnorm=I=" << std::fixed << std::setprecision(1) << cfg.target_lufs
           << ":TP=-1.5:LRA=11";
        append_filter(ln.str());
    }

    const char* out_fmt_name = av_get_sample_fmt_name(cfg.out_sample_fmt);
    std::ostringstream afmt;
    afmt << "aformat=sample_fmts=" << (out_fmt_name ? out_fmt_name : "fltp")
         << ":sample_rates=" << cfg.out_sample_rate
         << ":channel_layouts=" << layout_to_string(cfg.out_ch_layout);
    append_filter(afmt.str());

    ff::FilterInOutPtr outputs(avfilter_inout_alloc());
    ff::FilterInOutPtr inputs(avfilter_inout_alloc());
    if (!outputs || !inputs) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Failed to allocate audio filter inouts");
    }

    outputs->name = av_strdup("in");
    outputs->filter_ctx = src_ctx_;
    outputs->pad_idx = 0;
    outputs->next = nullptr;

    inputs->name = av_strdup("out");
    inputs->filter_ctx = sink_ctx_;
    inputs->pad_idx = 0;
    inputs->next = nullptr;

    AVFilterInOut* raw_inputs = inputs.release();
    AVFilterInOut* raw_outputs = outputs.release();
    ret = avfilter_graph_parse_ptr(graph_.get(), chain.str().c_str(), &raw_inputs, &raw_outputs,
                                   nullptr);
    avfilter_inout_free(&raw_inputs);
    avfilter_inout_free(&raw_outputs);
    if (ret < 0) {
        return Result<void>::fail(
            ErrorCode::FilterFailed,
            "Failed to parse audio filter graph '" + chain.str() + "': " + ff::err2str(ret), ret);
    }

    ret = avfilter_graph_config(graph_.get(), nullptr);
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to configure audio filter graph: " + ff::err2str(ret),
                                  ret);
    }
    return Result<void>::ok();
}

int AudioFilterGraph::push_frame(AVFrame* frame) {
    return av_buffersrc_add_frame_flags(src_ctx_, frame, AV_BUFFERSRC_FLAG_KEEP_REF);
}

int AudioFilterGraph::pull_frame(AVFrame* out_frame) {
    return av_buffersink_get_frame(sink_ctx_, out_frame);
}

AVRational AudioFilterGraph::output_time_base() const noexcept {
    return sink_ctx_ ? av_buffersink_get_time_base(sink_ctx_) : AVRational{1, 48000};
}

// ------------------------- AudioFifoAdapter -------------------------

AudioFifoAdapter::~AudioFifoAdapter() {
    if (has_layout_) {
        av_channel_layout_uninit(&ch_layout_);
        has_layout_ = false;
    }
}

Result<void> AudioFifoAdapter::init(AVSampleFormat fmt,
                                    int sample_rate,
                                    const AVChannelLayout& ch_layout,
                                    int frame_size) {
    if (has_layout_) {
        av_channel_layout_uninit(&ch_layout_);
        has_layout_ = false;
    }
    int ret = av_channel_layout_copy(&ch_layout_, &ch_layout);
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to copy audio channel layout: " + ff::err2str(ret), ret);
    }
    has_layout_ = true;
    sample_fmt_ = fmt;
    sample_rate_ = sample_rate;
    frame_size_ = frame_size > 0 ? frame_size : 1024;
    next_pts_ = 0;

    fifo_.reset(av_audio_fifo_alloc(sample_fmt_, ch_layout_.nb_channels, frame_size_ * 2));
    if (!fifo_) {
        return Result<void>::fail(ErrorCode::FilterFailed, "Failed to allocate AVAudioFifo");
    }
    return Result<void>::ok();
}

Result<void> AudioFifoAdapter::push(const AVFrame* frame) {
    if (!fifo_ || !frame || frame->nb_samples <= 0) {
        return Result<void>::ok();
    }
    const int needed = av_audio_fifo_size(fifo_.get()) + frame->nb_samples;
    int ret = av_audio_fifo_realloc(fifo_.get(), needed);
    if (ret < 0) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Failed to grow AVAudioFifo: " + ff::err2str(ret), ret);
    }
    ret = av_audio_fifo_write(fifo_.get(), reinterpret_cast<void**>(frame->extended_data),
                              frame->nb_samples);
    if (ret < frame->nb_samples) {
        return Result<void>::fail(ErrorCode::FilterFailed,
                                  "Short write to AVAudioFifo: " + ff::err2str(ret), ret);
    }
    return Result<void>::ok();
}

int AudioFifoAdapter::buffered_samples() const noexcept {
    return fifo_ ? av_audio_fifo_size(fifo_.get()) : 0;
}

bool AudioFifoAdapter::has_frame(bool flushing) const noexcept {
    const int avail = buffered_samples();
    if (flushing) {
        return avail > 0;
    }
    return avail >= frame_size_;
}

Result<ff::FramePtr> AudioFifoAdapter::pop(bool flushing, bool allow_small_last_frame) {
    const int avail = buffered_samples();
    if (avail <= 0) {
        return Result<ff::FramePtr>::fail(ErrorCode::FilterFailed, "Audio FIFO is empty");
    }
    const int to_read = std::min(avail, frame_size_);
    const int out_samples =
        (flushing && !allow_small_last_frame && to_read < frame_size_) ? frame_size_ : to_read;

    auto frame = ff::make_frame();
    if (!frame) {
        return Result<ff::FramePtr>::fail(ErrorCode::FilterFailed,
                                          "Failed to allocate audio output frame");
    }
    frame->nb_samples = out_samples;
    frame->format = sample_fmt_;
    frame->sample_rate = sample_rate_;
    int ret = av_channel_layout_copy(&frame->ch_layout, &ch_layout_);
    if (ret < 0) {
        return Result<ff::FramePtr>::fail(ErrorCode::FilterFailed,
                                          "Failed to copy layout to audio frame: " + ff::err2str(ret),
                                          ret);
    }
    ret = av_frame_get_buffer(frame.get(), 0);
    if (ret < 0) {
        return Result<ff::FramePtr>::fail(ErrorCode::FilterFailed,
                                          "Failed to allocate audio frame buffer: " + ff::err2str(ret),
                                          ret);
    }

    if (out_samples > to_read) {
        av_samples_set_silence(frame->extended_data, to_read, out_samples - to_read,
                               ch_layout_.nb_channels, sample_fmt_);
    }

    ret = av_audio_fifo_read(fifo_.get(), reinterpret_cast<void**>(frame->extended_data), to_read);
    if (ret < to_read) {
        return Result<ff::FramePtr>::fail(ErrorCode::FilterFailed,
                                          "Failed to read samples from AVAudioFifo: " +
                                              ff::err2str(ret),
                                          ret);
    }

    frame->pts = next_pts_;
    next_pts_ += out_samples;
    return Result<ff::FramePtr>::ok(std::move(frame));
}

}  // namespace f2o
