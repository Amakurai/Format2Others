#pragma once

#include <filesystem>
#include <functional>
#include <stop_token>

#include "f2o/common/result.hpp"
#include "f2o/model/media_types.hpp"

namespace f2o {

using ProgressCallback = std::function<void(const ProgressInfo&)>;

/// Zero-reencode packet-level remux & stream-copy extraction pipeline.
/// Supports video-to-video container remuxing, video-to-audio lossless track extraction,
/// trim seeking, metadata rewriting, and embedded cover art attachment.
class RemuxPipeline {
public:
    [[nodiscard]] static Result<ConversionStats> run(const MediaInfo& media,
                                                     const std::filesystem::path& output_path,
                                                     const TranscodeOptions& options,
                                                     const ExecutionPlan& plan,
                                                     std::stop_token stop_token,
                                                     const ProgressCallback& progress_cb = {});
};

}  // namespace f2o
