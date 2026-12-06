#include <gtest/gtest.h>

#include "f2o/probe/media_prober.hpp"
#include "test_fixtures.hpp"

TEST(MediaProberTest, ProbesVideoStreamsAndMetadata) {
    const auto& fx = f2o::test::ensure_fixtures();
    auto res = f2o::MediaProber::probe(fx.mp4_video);
    ASSERT_TRUE(res.is_ok()) << res.error().format();

    const auto& info = res.value();
    EXPECT_GT(info.file_size_bytes, 0u);
    EXPECT_NEAR(info.duration_sec, 4.0, 0.2);

    ASSERT_TRUE(info.has_video());
    EXPECT_EQ(info.video->codec_name, "h264");
    EXPECT_EQ(info.video->width, 640);
    EXPECT_EQ(info.video->height, 360);
    EXPECT_NEAR(info.video->fps, 25.0, 0.5);

    ASSERT_TRUE(info.has_audio());
    EXPECT_EQ(info.audio->codec_name, "aac");
    EXPECT_EQ(info.audio->sample_rate, 44100);
    EXPECT_EQ(info.audio->channels, 2);

    EXPECT_EQ(info.metadata.at("title"), "Sample Video");
    EXPECT_EQ(info.metadata.at("artist"), "Format2Others Lab");
    EXPECT_EQ(info.metadata.at("album"), "Test Suite");
}

TEST(MediaProberTest, FailsGracefullyOnMissingFile) {
    auto res = f2o::MediaProber::probe("/tmp/nonexistent_f2o_file_12345.mp4");
    ASSERT_TRUE(res.is_err());
    EXPECT_EQ(res.error().code, f2o::ErrorCode::FileNotFound);
}

TEST(CodecCapabilityDetectorTest, DetectsCoreSoftwareEncoders) {
    const auto& caps = f2o::CodecCapabilityDetector::detect();
    EXPECT_FALSE(caps.video_encoders.empty());
    EXPECT_FALSE(caps.audio_encoders.empty());
    EXPECT_TRUE(caps.has_encoder("libx264"));
    EXPECT_TRUE(caps.has_encoder("aac"));
    EXPECT_TRUE(caps.has_encoder("flac"));
    EXPECT_TRUE(caps.has_encoder("pcm_s16le"));
}
