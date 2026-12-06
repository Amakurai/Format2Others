#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "f2o/engine/task_scheduler.hpp"
#include "test_fixtures.hpp"

TEST(TaskSchedulerTest, ExecutesConcurrentBatchAndSupportsLiveCancel) {
    const auto& fx = f2o::test::ensure_fixtures();
    const auto dir = f2o::test::test_output_dir("scheduler");

    std::atomic<int> completed_count{0};
    std::atomic<int> canceled_count{0};

    f2o::SchedulerCallbacks cbs;
    cbs.on_task_updated = [&](const f2o::TaskSnapshot& snap) {
        if (snap.state == f2o::TaskState::Completed) {
            ++completed_count;
        } else if (snap.state == f2o::TaskState::Canceled) {
            ++canceled_count;
        }
    };

    f2o::TaskScheduler scheduler(2, cbs);

    // Enqueue 4 fast jobs (mix of remux + audio extraction)
    std::vector<std::uint64_t> fast_ids;
    for (int i = 0; i < 4; ++i) {
        f2o::TranscodeOptions opts;
        opts.mode = f2o::ConvertMode::VideoToAudio;
        opts.target_container = (i % 2 == 0) ? "m4a" : "mp3";
        opts.smart_remux = true;
        opts.cover_mode = f2o::CoverMode::None;
        const auto out = dir / ("batch_" + std::to_string(i) + "." + opts.target_container);
        fast_ids.push_back(scheduler.enqueue(fx.mp4_video, out, opts));
    }

    // Enqueue 2 heavier jobs and cancel the last one immediately while queued
    f2o::TranscodeOptions heavy;
    heavy.mode = f2o::ConvertMode::VideoToVideo;
    heavy.target_container = "webm";
    heavy.smart_remux = false;
    heavy.video_encoder = "libvpx-vp9";
    heavy.audio_encoder = "libopus";
    const auto cancel_out = dir / "canceled_job.webm";
    const auto cancel_id = scheduler.enqueue(fx.long_mp4, cancel_out, heavy);
    EXPECT_TRUE(scheduler.cancel(cancel_id));

    scheduler.wait_all();

    for (auto id : fast_ids) {
        auto snap = scheduler.snapshot(id);
        ASSERT_TRUE(snap.has_value());
        EXPECT_EQ(snap->state, f2o::TaskState::Completed) << snap->error_message;
        EXPECT_TRUE(std::filesystem::exists(snap->output_path));
    }

    auto canceled_snap = scheduler.snapshot(cancel_id);
    ASSERT_TRUE(canceled_snap.has_value());
    EXPECT_EQ(canceled_snap->state, f2o::TaskState::Canceled);
    EXPECT_FALSE(std::filesystem::exists(cancel_out));
    EXPECT_EQ(completed_count.load(), 4);
    EXPECT_GE(canceled_count.load(), 1);
}
