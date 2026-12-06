#include <gtest/gtest.h>

#include "f2o/engine/task_scheduler.hpp"
#include "f2o/probe/media_prober.hpp"
#include "test_fixtures.hpp"

TEST(TranscodePipelineTest, VideoToMp4WithScaleAndFps) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("transcode") / "scaled_320x180.mp4";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = false;
    opts.video_encoder = "libx264";
    opts.encoder_preset = "ultrafast";
    opts.audio_encoder = "aac";
    opts.width = 320;
    opts.height = 180;
    opts.fps = 15.0;
    opts.crf = 24;

    auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_FALSE(res.value().was_remux);

    auto probed = f2o::MediaProber::probe(out);
    ASSERT_TRUE(probed.is_ok()) << probed.error().format();
    ASSERT_TRUE(probed.value().has_video());
    EXPECT_EQ(probed.value().video->width, 320);
    EXPECT_EQ(probed.value().video->height, 180);
    EXPECT_NEAR(probed.value().video->fps, 15.0, 1.0);
    EXPECT_NEAR(probed.value().duration_sec, 4.0, 0.4);
}

TEST(TranscodePipelineTest, VideoToAudioMp3AndFlac) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto dir = f2o::test::test_output_dir("transcode");

    // MP4 -> MP3 320k
    {
        f2o::TranscodeOptions opts;
        opts.mode = f2o::ConvertMode::VideoToAudio;
        opts.target_container = "mp3";
        opts.audio_encoder = "libmp3lame";
        opts.audio_bitrate_bps = 320000;
        opts.cover_mode = f2o::CoverMode::None;

        const auto out = dir / "from_video.mp3";
        auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
        ASSERT_TRUE(res.is_ok()) << res.error().format();

        auto p = f2o::MediaProber::probe(out);
        ASSERT_TRUE(p.is_ok()) << p.error().format();
        EXPECT_FALSE(p.value().has_video());
        ASSERT_TRUE(p.value().has_audio());
        EXPECT_EQ(p.value().audio->codec_name, "mp3");
        EXPECT_NEAR(p.value().duration_sec, 4.0, 0.4);
    }

    // MP4 -> FLAC
    {
        f2o::TranscodeOptions opts;
        opts.mode = f2o::ConvertMode::VideoToAudio;
        opts.target_container = "flac";
        opts.audio_encoder = "flac";
        opts.cover_mode = f2o::CoverMode::None;

        const auto out = dir / "from_video.flac";
        auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
        ASSERT_TRUE(res.is_ok()) << res.error().format();

        auto p = f2o::MediaProber::probe(out);
        ASSERT_TRUE(p.is_ok()) << p.error().format();
        ASSERT_TRUE(p.value().has_audio());
        EXPECT_EQ(p.value().audio->codec_name, "flac");
        EXPECT_NEAR(p.value().duration_sec, 4.0, 0.4);
    }
}

TEST(TranscodePipelineTest, AudioToOpusWithLoudnormAndResample) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("transcode") / "normalized.opus";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::AudioToAudio;
    opts.target_container = "opus";
    opts.smart_remux = false;
    opts.audio_encoder = "libopus";
    opts.audio_bitrate_bps = 96000;
    opts.sample_rate = 48000;
    opts.channels = 1;  // downmix stereo -> mono
    opts.normalize_loudness = true;
    opts.target_lufs = -16.0;

    auto res = f2o::ConverterEngine::convert_sync(fx.wav_audio, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    auto p = f2o::MediaProber::probe(out);
    ASSERT_TRUE(p.is_ok()) << p.error().format();
    ASSERT_TRUE(p.value().has_audio());
    EXPECT_EQ(p.value().audio->codec_name, "opus");
    EXPECT_EQ(p.value().audio->sample_rate, 48000);
    EXPECT_EQ(p.value().audio->channels, 1);
    EXPECT_NEAR(p.value().duration_sec, 3.0, 0.4);
}

TEST(TranscodePipelineTest, VideoToWebmVp9Opus) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("transcode") / "web_clip.webm";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "webm";
    opts.video_encoder = "libvpx-vp9";
    opts.audio_encoder = "libopus";
    opts.width = 320;
    opts.height = 180;
    opts.crf = 34;
    opts.end_sec = 2.0;  // keep VP9 test crisp and fast

    auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    auto p = f2o::MediaProber::probe(out);
    ASSERT_TRUE(p.is_ok()) << p.error().format();
    ASSERT_TRUE(p.value().has_video());
    ASSERT_TRUE(p.value().has_audio());
    EXPECT_EQ(p.value().video->codec_name, "vp9");
    EXPECT_EQ(p.value().audio->codec_name, "opus");
    EXPECT_NEAR(p.value().duration_sec, 2.0, 0.5);
}
