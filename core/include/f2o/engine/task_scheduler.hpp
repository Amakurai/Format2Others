#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "f2o/common/result.hpp"
#include "f2o/model/media_types.hpp"
#include "f2o/pipeline/remux_pipeline.hpp"

namespace f2o {

/// Synchronous single-job facade: Probe -> Plan -> RemuxPipeline / TranscodePipeline.
class ConverterEngine {
public:
    [[nodiscard]] static Result<ConversionStats> convert_sync(
        const std::filesystem::path& input_path,
        const std::filesystem::path& output_path,
        const TranscodeOptions& options,
        std::stop_token stop_token = {},
        const ProgressCallback& progress_cb = {},
        const MediaInfo* preprobed_media = nullptr);
};

struct TaskSnapshot {
    std::uint64_t id = 0;
    std::filesystem::path input_path;
    std::filesystem::path output_path;
    TranscodeOptions options;
    std::optional<MediaInfo> media_info;
    std::optional<ExecutionPlan> plan;
    TaskState state = TaskState::Queued;
    ProgressInfo progress;
    std::optional<ConversionStats> stats;
    std::string error_message;
};

struct SchedulerCallbacks {
    std::function<void(const TaskSnapshot&)> on_task_updated;
    std::function<void(std::uint64_t task_id, const ProgressInfo&)> on_task_progress;
};

/// Multi-threaded asynchronous conversion task scheduler built on C++20 std::jthread
/// and std::stop_token with configurable concurrency, live cancellation, and retry.
class TaskScheduler {
public:
    explicit TaskScheduler(std::size_t max_concurrency = 2, SchedulerCallbacks callbacks = {});
    ~TaskScheduler();

    TaskScheduler(const TaskScheduler&) = delete;
    TaskScheduler& operator=(const TaskScheduler&) = delete;

    void set_callbacks(SchedulerCallbacks callbacks);
    void set_max_concurrency(std::size_t max_concurrency);
    [[nodiscard]] std::size_t max_concurrency() const noexcept;

    /// Enqueue a new conversion task. Returns its unique task id.
    [[nodiscard]] std::uint64_t enqueue(std::filesystem::path input_path,
                                        std::filesystem::path output_path,
                                        TranscodeOptions options,
                                        std::optional<MediaInfo> preprobed_media = std::nullopt);

    /// Cancel a queued or currently running task.
    bool cancel(std::uint64_t task_id);

    /// Cancel all queued and running tasks.
    void cancel_all();

    /// Retry a previously failed or canceled task with optional updated options.
    bool retry(std::uint64_t task_id,
               std::optional<TranscodeOptions> updated_options = std::nullopt,
               std::optional<std::filesystem::path> updated_output_path = std::nullopt);

    /// Block until all queued and running tasks reach a terminal state.
    void wait_all();

    [[nodiscard]] std::optional<TaskSnapshot> snapshot(std::uint64_t task_id) const;
    [[nodiscard]] std::vector<TaskSnapshot> all_snapshots() const;

private:
    struct JobRecord {
        TaskSnapshot snap;
        std::stop_source stop_source;
    };

    void worker_loop(std::stop_token pool_stop);
    void emit_update(const TaskSnapshot& snap);
    void emit_progress(std::uint64_t id, const ProgressInfo& prog);

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable idle_cv_;

    std::atomic<std::uint64_t> next_id_{1};
    std::size_t max_concurrency_ = 2;
    std::size_t active_workers_ = 0;
    bool shutting_down_ = false;

    std::unordered_map<std::uint64_t, std::shared_ptr<JobRecord>> jobs_;
    std::vector<std::uint64_t> job_order_;
    std::deque<std::uint64_t> pending_queue_;

    SchedulerCallbacks callbacks_;
    std::vector<std::jthread> workers_;
};

}  // namespace f2o
