#include "utils/logger.hpp"

#include <chrono>
#include <ctime>
#include <system_error>

namespace gfxl {

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::open(const std::filesystem::path& file) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_) {
        std::fclose(file_);
        file_ = nullptr;
    }
    path_ = file;
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
#ifdef _WIN32
    file_ = _wfopen(file.c_str(), L"ab");
#else
    file_ = std::fopen(file.c_str(), "ab");
#endif
    written_ = 0;
    if (file_) {
        std::fseek(file_, 0, SEEK_END);
        written_ = std::ftell(file_);
    }
}

void Logger::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_) {
        std::fclose(file_);
        file_ = nullptr;
    }
}

void Logger::rotateIfNeeded() {
    if (!file_ || written_ < kMaxBytes) return;
    std::fclose(file_);
    file_ = nullptr;
    std::error_code ec;
    auto rotated = path_;
    rotated += ".1";
    std::filesystem::remove(rotated, ec);
    std::filesystem::rename(path_, rotated, ec);
#ifdef _WIN32
    file_ = _wfopen(path_.c_str(), L"wb");
#else
    file_ = std::fopen(path_.c_str(), "wb");
#endif
    written_ = 0;
}

void Logger::write(LogLevel level, const char* component, const std::string& message) {
    if (level < minLevel_) return;
    static const char* names[] = {"DEBUG", "INFO", "WARN", "ERROR"};

    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%S", &tm);

    std::lock_guard<std::mutex> lock(mutex_);
    if (!file_) return;
    const int n = std::fprintf(file_, "%s.%03d [%s] [%s] %s\n", stamp, static_cast<int>(ms),
                               names[static_cast<int>(level)], component, message.c_str());
    std::fflush(file_);
    if (n > 0) written_ += n;
    rotateIfNeeded();
}

}  // namespace gfxl
