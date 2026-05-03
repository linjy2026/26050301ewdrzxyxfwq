#pragma once

#include "core/NonCopyable.hpp"
#include <string>
#include <mutex>
#include <fstream>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <iostream>

enum class LogLevel
{
    Debug,
    Info,
    Warning,
    Error
};

class Logger : private NonCopyable
{
public:
    static Logger& Instance();

    void SetLogLevel(LogLevel level);
    void SetLogFile(const std::string& filename);
    
    template<typename... Args>
    void Log(LogLevel level, Args&&... args)
    {
        if (level < m_currentLevel)
            return;

        std::ostringstream oss;
        WriteTimestamp(oss);
        WriteLevel(oss, level);
        FoldArgs(oss, std::forward<Args>(args)...);
        oss << std::endl;

        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_fileStream.is_open())
        {
            m_fileStream << oss.str();
            m_fileStream.flush();
        }
        std::cout << oss.str();
    }

private:
    Logger() = default;
    ~Logger();

    void WriteTimestamp(std::ostringstream& oss);
    void WriteLevel(std::ostringstream& oss, LogLevel level);
    
    template<typename T, typename... Args>
    void FoldArgs(std::ostringstream& oss, T&& first, Args&&... rest)
    {
        oss << std::forward<T>(first);
        FoldArgs(oss, std::forward<Args>(rest)...);
    }

    void FoldArgs(std::ostringstream&) {}

    LogLevel m_currentLevel = LogLevel::Info;
    std::ofstream m_fileStream;
    std::mutex m_mutex;
};

#define LOG_DEBUG(...) Logger::Instance().Log(LogLevel::Debug, __VA_ARGS__)
#define LOG_INFO(...) Logger::Instance().Log(LogLevel::Info, __VA_ARGS__)
#define LOG_WARN(...) Logger::Instance().Log(LogLevel::Warning, __VA_ARGS__)
#define LOG_ERROR(...) Logger::Instance().Log(LogLevel::Error, __VA_ARGS__)
