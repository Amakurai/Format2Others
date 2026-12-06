#include <gtest/gtest.h>

extern "C" {
#include <libavcodec/avcodec.h>
}

#include "f2o/planner/smart_planner.hpp"
#include "f2o/probe/media_prober.hpp"

namespace {

f2o::MediaInfo make_mock_h264_aac_video(double duration_sec = 60.0) {
    f2o::MediaInfo m;
    m.path = "mock.mkv";
    m.duration_sec = duration_sec;
    m.file_size_bytes = 25 * 1024 * 1024;
    m.video = f2o::VideoStreamInfo{0, AV_CODEC_ID_H264, "h264", 1920, 1080, 30.0, 3000000, "yuv420p"};
    m.audio = f2o::AudioStreamInfo{1, AV_CODEC_ID_AAC, "aac", 48000, 2, "stereo", 192000, "fltp"};
    return m;
}

}  // namespace

TEST(SmartPlannerTest, ChoosesSmartRemuxForCompatibleMkvToMp4) {
    const auto media = make_mock_h264_aac_video();
    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = true;

    auto res = f2o::SmartPlanner::plan(media, opts, f2o::CodecCapabilityDetector::detect());
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_TRUE(res.value().is_pure_remux);
    EXPECT_EQ(res.value().video_action, f2o::StreamAction::Copy);
    EXPECT_EQ(res.value().audio_action, f2o::StreamAction::Copy);
}

TEST(SmartPlannerTest, ChoosesAudioCopyForVideoToM4aExtract) {
    const auto media = make_mock_h264_aac_video();
    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToAudio;
    opts.target_container = "m4a";
    opts.smart_remux = true;

    auto res = f2o::SmartPlanner::plan(media, opts, f2o::CodecCapabilityDetector::detect());
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_TRUE(res.value().is_pure_remux);
    EXPECT_EQ(res.value().video_action, f2o::StreamAction::Drop);
    EXPECT_EQ(res.value().audio_action, f2o::StreamAction::Copy);
}

TEST(SmartPlannerTest, ForcesTranscodeWhenScalingOrLoudnormEnabled) {
    const auto media = make_mock_h264_aac_video();
    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.smart_remux = true;
    opts.width = 1280;
    opts.normalize_loudness = true;

    auto res = f2o::SmartPlanner::plan(media, opts, f2o::CodecCapabilityDetector::detect());
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_FALSE(res.value().is_pure_remux);
    EXPECT_TRUE(res.value().can_restore_remux);
    EXPECT_FALSE(res.value().remux_reason.empty());
    EXPECT_GT(res.value().estimated_output_bytes, 0u);
    EXPECT_EQ(res.value().video_action, f2o::StreamAction::Transcode);
    EXPECT_EQ(res.value().audio_action, f2o::StreamAction::Transcode);
}

TEST(SmartPlannerTest, ComputesTargetFileSizeBitrateBudgetAndRejectsTooSmall) {
    const auto media = make_mock_h264_aac_video(100.0);
    f2o::TranscodeOptions opts;
    opts.mode = f2o::ConvertMode::VideoToVideo;
    opts.target_container = "mp4";
    opts.quality_mode = f2o::QualityControlMode::TargetFileSize;
    opts.target_size_bytes = 10 * 1024 * 1024;  // 10 MB for 100s -> ~800 kbps total

    auto res = f2o::SmartPlanner::plan(media, opts, f2o::CodecCapabilityDetector::detect());
    ASSERT_TRUE(res.is_ok()) << res.error().format();
    EXPECT_FALSE(res.value().is_pure_remux);
    EXPECT_GT(res.value().planned_video_bitrate_bps, 500000);
    EXPECT_LT(res.value().planned_video_bitrate_bps + res.value().planned_audio_bitrate_bps,
              840000);
    EXPECT_TRUE(res.value().use_two_pass);

    // Impossibly small target size (10 KB for 100 seconds) must be rejected cleanly
    opts.target_size_bytes = 10 * 1024;
    auto tiny = f2o::SmartPlanner::plan(media, opts, f2o::CodecCapabilityDetector::detect());
    EXPECT_TRUE(tiny.is_err());
    EXPECT_EQ(tiny.error().code, f2o::ErrorCode::PlanFailed);
}
