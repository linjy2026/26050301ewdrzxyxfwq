#include "common/Logger.hpp"
#include <ctime>

Logger::~Logger()
{
    if (m_fileStream.is_open())
        m_fileStream.close();
}

Logger& Logger::Instance()
{
    static Logger instance;
    return instance;
}

void Logger::SetLogLevel(LogLevel level)
{
    m_currentLevel = level;
}

void Logger::SetLogFile(const std::string& filename)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_fileStream.is_open())
        m_fileStream.close();
    m_fileStream.open(filename, std::ios::app);
}

void Logger::WriteTimestamp(std::ostringstream& oss)
{
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;

    std::tm tm_now;
#ifdef _WIN32
    localtime_s(&tm_now, &time_t_now);
#else
    localtime_r(&time_t_now, &tm_now);
#endif

    oss << std::put_time(&tm_now, "[%Y-%m-%d %H:%M:%S.") 
        << std::setfill('0') << std::setw(3) << ms.count() << "] ";
}

void Logger::WriteLevel(std::ostringstream& oss, LogLevel level)
{
    switch (level)
    {
    case LogLevel::Debug:   oss << "[DEBUG] "; break;
    case LogLevel::Info:    oss << "[INFO] "; break;
    case LogLevel::Warning: oss << "[WARN] "; break;
    case LogLevel::Error:   oss << "[ERROR] "; break;
    }
}
