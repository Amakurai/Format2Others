#include <gtest/gtest.h>

#include "f2o/engine/task_scheduler.hpp"
#include "f2o/probe/media_prober.hpp"
#include "test_fixtures.hpp"

TEST(RemuxPipelineTest, SmartRemuxMkvToMp4ZeroReencode) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("remux") / "remuxed.mp4";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = true;

    auto res = f2o::ConverterEngine::convert_sync(fx.mkv_video, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_TRUE(res.value().was_remux);
    EXPECT_GT(res.value().output_bytes, 0u);

    auto probed = f2o::MediaProber::probe(out);
    ASSERT_TRUE(probed.is_ok()) << probed.error().format();
    ASSERT_TRUE(probed.value().has_video());
    ASSERT_TRUE(probed.value().has_audio());
    EXPECT_EQ(probed.value().video->codec_name, "h264");
    EXPECT_EQ(probed.value().audio->codec_name, "aac");
    EXPECT_NEAR(probed.value().duration_sec, 4.0, 0.3);
}

TEST(RemuxPipelineTest, LosslessExtractVideoToM4aAudio) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("remux") / "extracted.m4a";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToAudio;
    opts.target_container = "m4a";
    opts.smart_remux = true;
    opts.cover_mode = f2o::CoverMode::None;

    auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_TRUE(res.value().was_remux);

    auto probed = f2o::MediaProber::probe(out);
    ASSERT_TRUE(probed.is_ok()) << probed.error().format();
    EXPECT_FALSE(probed.value().has_video());
    ASSERT_TRUE(probed.value().has_audio());
    EXPECT_EQ(probed.value().audio->codec_name, "aac");
    EXPECT_NEAR(probed.value().duration_sec, 4.0, 0.3);
}
