#pragma once

#include "f2o/common/result.hpp"
#include "f2o/model/media_types.hpp"

namespace f2o {

class SmartPlanner {
public:
    /// Analyze input media, requested options, and system encoder capabilities to build
    /// an optimal ExecutionPlan (choosing lossless Smart Remux whenever possible,
    /// resolving encoders with hardware acceleration fallback, and computing bitrate
    /// budgets for target-file-size compression).
    [[nodiscard]] static Result<ExecutionPlan> plan(const MediaInfo& media,
                                                    const TranscodeOptions& options,
                                                    const SystemCapabilities& caps);

    [[nodiscard]] static bool is_video_codec_compatible(const std::string& container, int codec_id);
    [[nodiscard]] static bool is_audio_codec_compatible(const std::string& container, int codec_id);
    [[nodiscard]] static bool container_supports_cover(const std::string& container);
    [[nodiscard]] static std::string normalize_container(const std::string& container);
};

}  // namespace f2o
