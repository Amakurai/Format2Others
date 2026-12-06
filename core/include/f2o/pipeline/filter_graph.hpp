#pragma once

#include <cstdint>
#include <string>

#include "f2o/common/result.hpp"
#include "f2o/ffmpeg/ffmpeg_raii.hpp"

namespace f2o {

struct VideoFilterConfig {
    int in_width = 0;
    int in_height = 0;
    AVPixelFormat in_pix_fmt = AV_PIX_FMT_NONE;
    AVRational in_time_base{1, 1000};
    AVRational in_sar{1, 1};

    int out_width = 0;   // 0 = keep input (or aspect-scaled if out_height > 0)
    int out_height = 0;  // 0 = keep input (or aspect-scaled if out_width > 0)
    double out_fps = 0.0;
    AVPixelFormat out_pix_fmt = AV_PIX_FMT_YUV420P;
};

class VideoFilterGraph {
public:
    VideoFilterGraph() = default;

    [[nodiscard]] Result<void> init(const VideoFilterConfig& cfg);
    [[nodiscard]] int push_frame(AVFrame* frame);
    [[nodiscard]] int pull_frame(AVFrame* out_frame);
    [[nodiscard]] AVRational output_time_base() const noexcept;

private:
    ff::FilterGraphPtr graph_;
    AVFilterContext* src_ctx_ = nullptr;
    AVFilterContext* sink_ctx_ = nullptr;
};

struct AudioFilterConfig {
    int in_sample_rate = 0;
    AVSampleFormat in_sample_fmt = AV_SAMPLE_FMT_NONE;
    AVChannelLayout in_ch_layout{};
    AVRational in_time_base{1, 48000};

    int out_sample_rate = 0;
    AVSampleFormat out_sample_fmt = AV_SAMPLE_FMT_FLTP;
    AVChannelLayout out_ch_layout{};
    bool normalize_loudness = false;
    double target_lufs = -16.0;
};

class AudioFilterGraph {
public:
    AudioFilterGraph() = default;

    [[nodiscard]] Result<void> init(const AudioFilterConfig& cfg);
    [[nodiscard]] int push_frame(AVFrame* frame);
    [[nodiscard]] int pull_frame(AVFrame* out_frame);
    [[nodiscard]] AVRational output_time_base() const noexcept;

private:
    ff::FilterGraphPtr graph_;
    AVFilterContext* src_ctx_ = nullptr;
    AVFilterContext* sink_ctx_ = nullptr;
};

/// Re-chunks filtered audio frames into exact encoder frame_size blocks via AVAudioFifo,
/// maintaining strictly monotonic sample PTS and safe AVChannelLayout ownership.
class AudioFifoAdapter {
public:
    AudioFifoAdapter() = default;
    ~AudioFifoAdapter();

    AudioFifoAdapter(const AudioFifoAdapter&) = delete;
    AudioFifoAdapter& operator=(const AudioFifoAdapter&) = delete;

    [[nodiscard]] Result<void> init(AVSampleFormat fmt,
                                    int sample_rate,
                                    const AVChannelLayout& ch_layout,
                                    int frame_size);

    [[nodiscard]] Result<void> push(const AVFrame* frame);
    [[nodiscard]] bool has_frame(bool flushing) const noexcept;
    [[nodiscard]] Result<ff::FramePtr> pop(bool flushing, bool allow_small_last_frame);
    [[nodiscard]] int buffered_samples() const noexcept;

private:
    ff::AudioFifoPtr fifo_;
    AVSampleFormat sample_fmt_ = AV_SAMPLE_FMT_NONE;
    int sample_rate_ = 0;
    AVChannelLayout ch_layout_{};
    bool has_layout_ = false;
    int frame_size_ = 0;
    std::int64_t next_pts_ = 0;
};

}  // namespace f2o
