#include <gtest/gtest.h>

#include "f2o/engine/task_scheduler.hpp"
#include "f2o/probe/media_prober.hpp"
#include "test_fixtures.hpp"

TEST(PreprocessTest, ExactTrimRangeDurationMatches) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("preprocess") / "trimmed.mp4";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = false;
    opts.video_encoder = "libx264";
    opts.encoder_preset = "ultrafast";
    opts.audio_encoder = "aac";
    opts.start_sec = 1.5;
    opts.end_sec = 4.0;

    auto res = f2o::ConverterEngine::convert_sync(fx.long_mp4, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    auto p = f2o::MediaProber::probe(out);
    ASSERT_TRUE(p.is_ok()) << p.error().format();
    EXPECT_NEAR(p.value().duration_sec, 2.5, 0.35);
}

TEST(PreprocessTest, StripAudioProducesSilentVideo) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("preprocess") / "muted.mp4";

    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = true;
    opts.strip_audio = true;

    auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    auto p = f2o::MediaProber::probe(out);
    ASSERT_TRUE(p.is_ok()) << p.error().format();
    EXPECT_TRUE(p.value().has_video());
    EXPECT_FALSE(p.value().has_audio());
}

TEST(PreprocessTest, TargetFileSizeTwoPassHitsBudget) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto out = f2o::test::test_output_dir("preprocess") / "target_size_400kb.mp4";

    constexpr std::uint64_t kTargetBytes = 400 * 1024;  // 400 KB for 6s video (~533 kbps)
    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = false;
    opts.video_encoder = "libx264";
    opts.encoder_preset = "fast";
    opts.audio_encoder = "aac";
    opts.quality_mode = f2o::QualityControlMode::TargetFileSize;
    opts.target_size_bytes = kTargetBytes;
    opts.two_pass = true;

    bool saw_pass2 = false;
    auto res = f2o::ConverterEngine::convert_sync(
        fx.long_mp4, out, opts, {},
        [&](const f2o::ProgressInfo& prog) {
            if (prog.total_passes == 2 && prog.current_pass == 2) {
                saw_pass2 = true;
            }
        });
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_TRUE(saw_pass2);

    // Output size should be reasonably close to target (within +/- 20% for a short 6s synthetic clip)
    const double ratio =
        static_cast<double>(res.value().output_bytes) / static_cast<double>(kTargetBytes);
    EXPECT_GT(ratio, 0.55) << "Output unexpectedly small: " << res.value().output_bytes;
    EXPECT_LT(ratio, 1.20) << "Output exceeded target budget: " << res.value().output_bytes;
}
