#pragma once

#include <filesystem>

#include "f2o/common/result.hpp"
#include "f2o/model/media_types.hpp"

namespace f2o {

class MediaProber {
public:
    /// Probe container, video/audio streams, embedded cover art, and metadata using libavformat.
    [[nodiscard]] static Result<MediaInfo> probe(const std::filesystem::path& path);
};

class CodecCapabilityDetector {
public:
    /// Detect available software and hardware video/audio encoders in the linked FFmpeg libraries.
    [[nodiscard]] static const SystemCapabilities& detect();
};

}  // namespace f2o
