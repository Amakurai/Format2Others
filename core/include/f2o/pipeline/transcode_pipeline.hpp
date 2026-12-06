#pragma once

#include <filesystem>
#include <stop_token>

#include "f2o/common/result.hpp"
#include "f2o/model/media_types.hpp"
#include "f2o/pipeline/remux_pipeline.hpp"

namespace f2o {

/// Full FFmpeg C API transcode pipeline:
/// Demux -> Seek/Exact-Trim -> Decode -> FilterGraph (Scale/FPS/Resample/Loudnorm)
///       -> AudioFifo -> Encode (CRF / ABR / VBV / 2-Pass) -> Flush -> Mux.
/// Also supports hybrid mode (e.g. lossless video copy + transcoded audio, or vice versa).
class TranscodePipeline {
public:
    [[nodiscard]] static Result<ConversionStats> run(const MediaInfo& media,
                                                     const std::filesystem::path& output_path,
                                                     const TranscodeOptions& options,
                                                     const ExecutionPlan& plan,
                                                     std::stop_token stop_token,
                                                     const ProgressCallback& progress_cb = {});
};

}  // namespace f2o
