#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace f2o {

enum class ErrorCode : std::uint8_t {
    None = 0,
    InvalidArgument,
    FileNotFound,
    IoError,
    UnsupportedFormat,
    UnsupportedCodec,
    ProbeFailed,
    PlanFailed,
    RemuxFailed,
    DecodeFailed,
    FilterFailed,
    EncodeFailed,
    MuxFailed,
    CoverFailed,
    Canceled,
    InternalError
};

struct Error {
    ErrorCode code = ErrorCode::InternalError;
    std::string message;
    int ffmpeg_err = 0;

    [[nodiscard]] std::string format() const {
        if (ffmpeg_err != 0) {
            return message + " (ffmpeg_err=" + std::to_string(ffmpeg_err) + ")";
        }
        return message;
    }
};

template <typename T>
class Result {
public:
    static Result ok(T value) { return Result(std::move(value)); }

    static Result fail(ErrorCode code, std::string message, int ffmpeg_err = 0) {
        return Result(Error{code, std::move(message), ffmpeg_err});
    }

    static Result fail(Error err) { return Result(std::move(err)); }

    [[nodiscard]] bool is_ok() const noexcept { return std::holds_alternative<T>(data_); }
    [[nodiscard]] bool is_err() const noexcept { return !is_ok(); }
    [[nodiscard]] explicit operator bool() const noexcept { return is_ok(); }

    [[nodiscard]] T& value() & { return std::get<T>(data_); }
    [[nodiscard]] const T& value() const& { return std::get<T>(data_); }
    [[nodiscard]] T&& value() && { return std::get<T>(std::move(data_)); }

    [[nodiscard]] const Error& error() const& { return std::get<Error>(data_); }
    [[nodiscard]] Error&& error() && { return std::get<Error>(std::move(data_)); }

private:
    explicit Result(T value) : data_(std::move(value)) {}
    explicit Result(Error err) : data_(std::move(err)) {}

    std::variant<T, Error> data_;
};

template <>
class Result<void> {
public:
    static Result ok() { return Result(); }

    static Result fail(ErrorCode code, std::string message, int ffmpeg_err = 0) {
        return Result(Error{code, std::move(message), ffmpeg_err});
    }

    static Result fail(Error err) { return Result(std::move(err)); }

    [[nodiscard]] bool is_ok() const noexcept { return !error_.has_value(); }
    [[nodiscard]] bool is_err() const noexcept { return error_.has_value(); }
    [[nodiscard]] explicit operator bool() const noexcept { return is_ok(); }

    [[nodiscard]] const Error& error() const& { return *error_; }
    [[nodiscard]] Error&& error() && { return std::move(*error_); }

private:
    Result() = default;
    explicit Result(Error err) : error_(std::move(err)) {}

    std::optional<Error> error_;
};

}  // namespace f2o
