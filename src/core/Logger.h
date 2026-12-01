#pragma once

// ============================================================================
// Logger.h - 轻量日志工具
// 插件运行在宿主进程中，无法使用 stdout，故提供可注入的日志回调。
// ============================================================================

#include <string>
#include <functional>
#include <mutex>

namespace dvbeauty {

class Logger {
public:
    enum class Level { Debug = 0, Info = 1, Warn = 2, Error = 3 };

    using Sink = std::function<void(Level, const std::string &)>;

    static Logger &instance() {
        static Logger logger;
        return logger;
    }

    void setSink(Sink sink) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_sink = std::move(sink);
    }

    void setLevel(Level level) { m_level = level; }

    void log(Level level, const std::string &msg) {
        if (static_cast<int>(level) < static_cast<int>(m_level)) return;
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_sink) m_sink(level, msg);
    }

    void debug(const std::string &m) { log(Level::Debug, m); }
    void info(const std::string &m) { log(Level::Info, m); }
    void warn(const std::string &m) { log(Level::Warn, m); }
    void error(const std::string &m) { log(Level::Error, m); }

private:
    Logger() = default;
    Sink  m_sink;
    Level m_level = Level::Info;
    std::mutex m_mutex;
};

} // namespace dvbeauty

// 便捷宏
#define DV_LOG_DEBUG(m) dvbeauty::Logger::instance().debug(m)
#define DV_LOG_INFO(m)  dvbeauty::Logger::instance().info(m)
#define DV_LOG_WARN(m)  dvbeauty::Logger::instance().warn(m)
#define DV_LOG_ERROR(m) dvbeauty::Logger::instance().error(m)
