#include <gtest/gtest.h>

#include "f2o/engine/task_scheduler.hpp"
#include "f2o/media/cover_extractor.hpp"
#include "f2o/probe/media_prober.hpp"
#include "test_fixtures.hpp"

TEST(MetadataCoverTest, ExtractVideoFrameProducesValidJpeg) {
    const auto& fx = f2o::test::ensure_fixtures();
    auto res = f2o::CoverExtractor::extract_video_frame(fx.mp4_video, 1.5, 400);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    const auto& img = res.value();
    EXPECT_EQ(img.mime_type, "image/jpeg");
    EXPECT_LE(img.width, 400);
    EXPECT_GT(img.width, 0);
    EXPECT_GT(img.height, 0);
    ASSERT_GE(img.data.size(), 4u);
    EXPECT_EQ(img.data[0], 0xFF);
    EXPECT_EQ(img.data[1], 0xD8);
}

TEST(MetadataCoverTest, EmbedsVideoFrameCoverAndCustomMetadataIntoMp3M4aFlac) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto dir = f2o::test::test_output_dir("metadata_cover");

    struct Case {
        std::string ext;
        std::string acodec;
        bool smart_remux;
    };
    const std::vector<Case> cases = {
        {"mp3", "libmp3lame", false},
        {"m4a", "aac", true},   // lossless AAC extract + video frame cover!
        {"flac", "flac", false},
    };

    for (const auto& c : cases) {
        const auto out = dir / ("with_cover." + c.ext);
        f2o::TranscodeOptions opts;
        opts.mode = f2o::ConvertMode::VideoToAudio;
        opts.target_container = c.ext;
        opts.audio_encoder = c.acodec;
        opts.smart_remux = c.smart_remux;
        opts.audio_bitrate_bps = 192000;
        opts.cover_mode = f2o::CoverMode::ExtractVideoFrame;
        opts.cover_frame_time_sec = 1.0;
        opts.metadata_overrides["title"] = "Custom Track Title";
        opts.metadata_overrides["artist"] = "Custom Artist";
        opts.metadata_overrides["album"] = "Custom Album";

        auto res = f2o::ConverterEngine::convert_sync(fx.mp4_video, out, opts);
        ASSERT_TRUE(res.is_ok()) << "Format " << c.ext << ": " << res.error().format();

        auto probed = f2o::MediaProber::probe(out);
        ASSERT_TRUE(probed.is_ok()) << "Probe " << c.ext << ": " << probed.error().format();

        EXPECT_FALSE(probed.value().has_video()) << "Format " << c.ext;
        EXPECT_TRUE(probed.value().has_audio()) << "Format " << c.ext;
        EXPECT_TRUE(probed.value().has_attached_cover) << "Missing embedded cover in " << c.ext;
        EXPECT_EQ(probed.value().metadata["title"], "Custom Track Title") << "Format " << c.ext;
        EXPECT_EQ(probed.value().metadata["artist"], "Custom Artist") << "Format " << c.ext;
        EXPECT_EQ(probed.value().metadata["album"], "Custom Album") << "Format " << c.ext;

        // Also verify CoverExtractor can read back the embedded cover
        auto back = f2o::CoverExtractor::extract_embedded_cover(out);
        ASSERT_TRUE(back.is_ok()) << "Readback cover failed for " << c.ext << ": "
                                  << back.error().format();
        EXPECT_GT(back.value().data.size(), 100u);
    }
}
