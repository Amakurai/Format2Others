#include "f2o/engine/task_scheduler.hpp"

#include <algorithm>

#include "f2o/pipeline/remux_pipeline.hpp"
#include "f2o/pipeline/transcode_pipeline.hpp"
#include "f2o/planner/smart_planner.hpp"
#include "f2o/probe/media_prober.hpp"

namespace f2o {

Result<ConversionStats> ConverterEngine::convert_sync(const std::filesystem::path& input_path,
                                                      const std::filesystem::path& output_path,
                                                      const TranscodeOptions& options,
                                                      std::stop_token stop_token,
                                                      const ProgressCallback& progress_cb,
                                                      const MediaInfo* preprobed_media) {
    if (stop_token.stop_requested()) {
        return Result<ConversionStats>::fail(ErrorCode::Canceled, "Conversion canceled");
    }

    MediaInfo local_media;
    const MediaInfo* media_ptr = preprobed_media;
    if (media_ptr == nullptr) {
        auto probe_res = MediaProber::probe(input_path);
        if (!probe_res) {
            return Result<ConversionStats>::fail(std::move(probe_res).error());
        }
        local_media = std::move(probe_res).value();
        media_ptr = &local_media;
    }

    const auto& caps = CodecCapabilityDetector::detect();
    auto plan_res = SmartPlanner::plan(*media_ptr, options, caps);
    if (!plan_res) {
        return Result<ConversionStats>::fail(std::move(plan_res).error());
    }
    const auto plan = std::move(plan_res).value();

    if (plan.is_pure_remux) {
        return RemuxPipeline::run(*media_ptr, output_path, options, plan, stop_token, progress_cb);
    }
    return TranscodePipeline::run(*media_ptr, output_path, options, plan, stop_token, progress_cb);
}

// ------------------------- TaskScheduler -------------------------

TaskScheduler::TaskScheduler(std::size_t max_concurrency, SchedulerCallbacks callbacks)
    : max_concurrency_(std::max<std::size_t>(1, max_concurrency)),
      callbacks_(std::move(callbacks)) {
    const std::size_t hw = std::max<std::size_t>(2, std::thread::hardware_concurrency());
    const std::size_t pool_size = std::min<std::size_t>(std::max(max_concurrency_, std::size_t{4}), hw);
    workers_.reserve(pool_size);
    for (std::size_t i = 0; i < pool_size; ++i) {
        workers_.emplace_back([this](std::stop_token st) { worker_loop(st); });
    }
}

TaskScheduler::~TaskScheduler() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutting_down_ = true;
        for (auto& [id, rec] : jobs_) {
            rec->stop_source.request_stop();
        }
        pending_queue_.clear();
    }
    for (auto& w : workers_) {
        w.request_stop();
    }
    cv_.notify_all();
    workers_.clear();
}

void TaskScheduler::set_callbacks(SchedulerCallbacks callbacks) {
    std::lock_guard<std::mutex> lock(mutex_);
    callbacks_ = std::move(callbacks);
}

void TaskScheduler::set_max_concurrency(std::size_t max_concurrency) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        max_concurrency_ = std::max<std::size_t>(1, max_concurrency);
    }
    cv_.notify_all();
}

std::size_t TaskScheduler::max_concurrency() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return max_concurrency_;
}

std::uint64_t TaskScheduler::enqueue(std::filesystem::path input_path,
                                     std::filesystem::path output_path,
                                     TranscodeOptions options,
                                     std::optional<MediaInfo> preprobed_media) {
    const std::uint64_t id = next_id_.fetch_add(1, std::memory_order_relaxed);
    auto rec = std::make_shared<JobRecord>();
    rec->snap.id = id;
    rec->snap.input_path = std::move(input_path);
    rec->snap.output_path = std::move(output_path);
    rec->snap.options = std::move(options);
    rec->snap.media_info = std::move(preprobed_media);
    rec->snap.state = TaskState::Queued;

    TaskSnapshot copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        jobs_[id] = rec;
        job_order_.push_back(id);
        pending_queue_.push_back(id);
        copy = rec->snap;
    }

    emit_update(copy);
    cv_.notify_one();
    return id;
}

bool TaskScheduler::cancel(std::uint64_t task_id) {
    TaskSnapshot copy;
    bool emit = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(task_id);
        if (it == jobs_.end()) return false;
        auto& rec = it->second;
        if (rec->snap.state == TaskState::Completed || rec->snap.state == TaskState::Failed ||
            rec->snap.state == TaskState::Canceled) {
            return false;
        }
        rec->stop_source.request_stop();

        // If still queued, transition to Canceled immediately
        auto qit = std::find(pending_queue_.begin(), pending_queue_.end(), task_id);
        if (qit != pending_queue_.end()) {
            pending_queue_.erase(qit);
            rec->snap.state = TaskState::Canceled;
            rec->snap.error_message = "任务已取消";
            copy = rec->snap;
            emit = true;
        }
    }
    if (emit) {
        emit_update(copy);
        idle_cv_.notify_all();
    }
    return true;
}

void TaskScheduler::cancel_all() {
    std::vector<TaskSnapshot> canceled_queued;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_queue_.clear();
        for (auto& [id, rec] : jobs_) {
            if (rec->snap.state == TaskState::Queued) {
                rec->stop_source.request_stop();
                rec->snap.state = TaskState::Canceled;
                rec->snap.error_message = "任务已取消";
                canceled_queued.push_back(rec->snap);
            } else if (rec->snap.state == TaskState::Planning ||
                       rec->snap.state == TaskState::Running) {
                rec->stop_source.request_stop();
            }
        }
    }
    for (const auto& snap : canceled_queued) {
        emit_update(snap);
    }
    idle_cv_.notify_all();
}

bool TaskScheduler::retry(std::uint64_t task_id,
                          std::optional<TranscodeOptions> updated_options,
                          std::optional<std::filesystem::path> updated_output_path) {
    TaskSnapshot copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(task_id);
        if (it == jobs_.end()) return false;
        auto& rec = it->second;
        if (rec->snap.state != TaskState::Failed && rec->snap.state != TaskState::Canceled) {
            return false;
        }
        if (updated_options.has_value()) {
            rec->snap.options = std::move(*updated_options);
        }
        if (updated_output_path.has_value()) {
            rec->snap.output_path = std::move(*updated_output_path);
        }
        rec->stop_source = std::stop_source{};
        rec->snap.state = TaskState::Queued;
        rec->snap.progress = ProgressInfo{};
        rec->snap.stats.reset();
        rec->snap.error_message.clear();
        pending_queue_.push_back(task_id);
        copy = rec->snap;
    }
    emit_update(copy);
    cv_.notify_one();
    return true;
}

void TaskScheduler::wait_all() {
    std::unique_lock<std::mutex> lock(mutex_);
    idle_cv_.wait(lock, [this]() { return pending_queue_.empty() && active_workers_ == 0; });
}

std::optional<TaskSnapshot> TaskScheduler::snapshot(std::uint64_t task_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = jobs_.find(task_id);
    if (it == jobs_.end()) return std::nullopt;
    return it->second->snap;
}

std::vector<TaskSnapshot> TaskScheduler::all_snapshots() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<TaskSnapshot> out;
    out.reserve(job_order_.size());
    for (std::uint64_t id : job_order_) {
        auto it = jobs_.find(id);
        if (it != jobs_.end()) {
            out.push_back(it->second->snap);
        }
    }
    return out;
}

void TaskScheduler::emit_update(const TaskSnapshot& snap) {
    std::function<void(const TaskSnapshot&)> cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cb = callbacks_.on_task_updated;
    }
    if (cb) {
        cb(snap);
    }
}

void TaskScheduler::emit_progress(std::uint64_t id, const ProgressInfo& prog) {
    std::function<void(std::uint64_t, const ProgressInfo&)> cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cb = callbacks_.on_task_progress;
    }
    if (cb) {
        cb(id, prog);
    }
}

void TaskScheduler::worker_loop(std::stop_token pool_stop) {
    while (true) {
        std::shared_ptr<JobRecord> job;
        std::stop_token job_stop;
        std::filesystem::path input_path;
        std::filesystem::path output_path;
        TranscodeOptions options;
        std::optional<MediaInfo> media_opt;
        std::uint64_t job_id = 0;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this, &pool_stop]() {
                return shutting_down_ || pool_stop.stop_requested() ||
                       (!pending_queue_.empty() && active_workers_ < max_concurrency_);
            });
            if (shutting_down_ || pool_stop.stop_requested()) {
                return;
            }
            if (pending_queue_.empty() || active_workers_ >= max_concurrency_) {
                continue;
            }

            job_id = pending_queue_.front();
            pending_queue_.pop_front();
            auto it = jobs_.find(job_id);
            if (it == jobs_.end()) {
                continue;
            }
            job = it->second;
            ++active_workers_;
            job->snap.state = TaskState::Planning;
            job_stop = job->stop_source.get_token();
            input_path = job->snap.input_path;
            output_path = job->snap.output_path;
            options = job->snap.options;
            media_opt = job->snap.media_info;
        }

        auto finish_worker = [&]() {
            std::lock_guard<std::mutex> lock(mutex_);
            --active_workers_;
            if (pending_queue_.empty() && active_workers_ == 0) {
                idle_cv_.notify_all();
            }
            cv_.notify_one();
        };

        // 1. Probe if not preprobed
        if (!media_opt.has_value()) {
            auto probe_res = MediaProber::probe(input_path);
            if (!probe_res) {
                TaskSnapshot copy;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    job->snap.state = TaskState::Failed;
                    job->snap.error_message = probe_res.error().format();
                    copy = job->snap;
                }
                emit_update(copy);
                finish_worker();
                continue;
            }
            media_opt = std::move(probe_res).value();
        }

        // 2. Plan
        const auto& caps = CodecCapabilityDetector::detect();
        auto plan_res = SmartPlanner::plan(*media_opt, options, caps);
        if (!plan_res) {
            TaskSnapshot copy;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                job->snap.media_info = media_opt;
                job->snap.state = TaskState::Failed;
                job->snap.error_message = plan_res.error().format();
                copy = job->snap;
            }
            emit_update(copy);
            finish_worker();
            continue;
        }
        const auto plan = std::move(plan_res).value();

        // Transition to Running
        {
            TaskSnapshot copy;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                job->snap.media_info = media_opt;
                job->snap.plan = plan;
                job->snap.state = TaskState::Running;
                copy = job->snap;
            }
            emit_update(copy);
        }

        // 3. Execute pipeline
        auto progress_cb = [this, job, job_id](const ProgressInfo& prog) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                job->snap.progress = prog;
            }
            emit_progress(job_id, prog);
        };

        auto run_res = plan.is_pure_remux
                           ? RemuxPipeline::run(*media_opt, output_path, options, plan, job_stop,
                                                progress_cb)
                           : TranscodePipeline::run(*media_opt, output_path, options, plan,
                                                    job_stop, progress_cb);

        TaskSnapshot final_copy;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (run_res) {
                job->snap.state = TaskState::Completed;
                job->snap.stats = std::move(run_res).value();
                job->snap.progress.percent = 100.0;
                job->snap.error_message.clear();
            } else if (run_res.error().code == ErrorCode::Canceled || job_stop.stop_requested()) {
                job->snap.state = TaskState::Canceled;
                job->snap.error_message = "任务已取消";
            } else {
                job->snap.state = TaskState::Failed;
                job->snap.error_message = run_res.error().format();
            }
            final_copy = job->snap;
        }
        emit_update(final_copy);
        finish_worker();
    }
}

}  // namespace f2o
