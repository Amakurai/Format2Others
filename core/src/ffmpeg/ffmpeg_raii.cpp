#include "f2o/ffmpeg/ffmpeg_raii.hpp"

#include <array>
#include <mutex>

namespace f2o::ff {

std::string err2str(int errnum) {
    std::array<char, AV_ERROR_MAX_STRING_SIZE> buf{};
    av_strerror(errnum, buf.data(), buf.size());
    return std::string(buf.data());
}

void init_ffmpeg_logging(int level) {
    static std::once_flag once;
    std::call_once(once, [level]() { av_log_set_level(level); });
}

FramePtr make_frame() {
    return FramePtr(av_frame_alloc());
}

PacketPtr make_packet() {
    return PacketPtr(av_packet_alloc());
}

Result<InputFormatPtr> open_input(const std::filesystem::path& path) {
    init_ffmpeg_logging();
    if (!std::filesystem::exists(path)) {
        return Result<InputFormatPtr>::fail(ErrorCode::FileNotFound,
                                            "Input file not found: " + path.string());
    }

    AVFormatContext* raw = nullptr;
    const std::string path_str = path.string();
    int ret = avformat_open_input(&raw, path_str.c_str(), nullptr, nullptr);
    if (ret < 0 || raw == nullptr) {
        return Result<InputFormatPtr>::fail(
            ErrorCode::ProbeFailed,
            "Failed to open input '" + path_str + "': " + err2str(ret), ret);
    }

    InputFormatPtr ctx(raw);
    ret = avformat_find_stream_info(ctx.get(), nullptr);
    if (ret < 0) {
        return Result<InputFormatPtr>::fail(
            ErrorCode::ProbeFailed,
            "Failed to read stream info from '" + path_str + "': " + err2str(ret), ret);
    }
    return Result<InputFormatPtr>::ok(std::move(ctx));
}

Result<OutputFormatPtr> alloc_output(const std::filesystem::path& path,
                                     const std::string& format_name) {
    init_ffmpeg_logging();
    AVFormatContext* raw = nullptr;
    const char* fmt_cstr = format_name.empty() ? nullptr : format_name.c_str();
    const std::string path_str = path.string();
    int ret = avformat_alloc_output_context2(&raw, nullptr, fmt_cstr, path_str.c_str());
    if (ret < 0 || raw == nullptr) {
        return Result<OutputFormatPtr>::fail(
            ErrorCode::UnsupportedFormat,
            "Failed to allocate output context for '" + path_str + "': " + err2str(ret), ret);
    }
    return Result<OutputFormatPtr>::ok(OutputFormatPtr(raw));
}

Result<void> open_output_io(AVFormatContext* out_ctx, const std::filesystem::path& path) {
    if (out_ctx == nullptr || out_ctx->oformat == nullptr) {
        return Result<void>::fail(ErrorCode::InvalidArgument, "Null output format context");
    }
    if ((out_ctx->oformat->flags & AVFMT_NOFILE) != 0) {
        return Result<void>::ok();
    }
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    const std::string path_str = path.string();
    int ret = avio_open(&out_ctx->pb, path_str.c_str(), AVIO_FLAG_WRITE);
    if (ret < 0) {
        return Result<void>::fail(
            ErrorCode::IoError,
            "Failed to open output file '" + path_str + "': " + err2str(ret), ret);
    }
    return Result<void>::ok();
}

}  // namespace f2o::ff
