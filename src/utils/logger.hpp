#pragma once

#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>

namespace gfxl {

enum class LogLevel { Debug = 0, Info, Warn, Error };

// Thread-safe file logger. Each line: "<ISO time> [LEVEL] [component] message".
// The file is capped at kMaxBytes: when exceeded it is rotated to <name>.1.
class Logger {
public:
    static Logger& instance();

    void open(const std::filesystem::path& file);
    void close();
    void setMinLevel(LogLevel level) { minLevel_ = level; }

    void write(LogLevel level, const char* component, const std::string& message);

    template <typename... Args>
    void logf(LogLevel level, const char* component, const char* fmt, Args... args) {
        if (level < minLevel_) return;
        char buf[1024];
        std::snprintf(buf, sizeof(buf), fmt, args...);
        write(level, component, buf);
    }

    static constexpr long long kMaxBytes = 1024 * 1024;

private:
    Logger() = default;
    void rotateIfNeeded();

    std::mutex mutex_;
    std::FILE* file_ = nullptr;
    std::filesystem::path path_;
    long long written_ = 0;
    LogLevel minLevel_ = LogLevel::Info;
};

}  // namespace gfxl

#define GFXL_LOG(level, component, ...) ::gfxl::Logger::instance().logf(level, component, __VA_ARGS__)
#define LOG_DEBUG(c, ...) GFXL_LOG(::gfxl::LogLevel::Debug, c, __VA_ARGS__)
#define LOG_INFO(c, ...)  GFXL_LOG(::gfxl::LogLevel::Info, c, __VA_ARGS__)
#define LOG_WARN(c, ...)  GFXL_LOG(::gfxl::LogLevel::Warn, c, __VA_ARGS__)
#define LOG_ERROR(c, ...) GFXL_LOG(::gfxl::LogLevel::Error, c, __VA_ARGS__)
