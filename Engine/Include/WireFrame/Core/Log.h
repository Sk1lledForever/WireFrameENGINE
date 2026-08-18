#pragma once

#include "WireFrame/Core/Base.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/ringbuffer_sink.h>

namespace WireFrame {

class WF_API Log {
public:
    static void Init();

    static std::shared_ptr<spdlog::logger>& GetCoreLogger() { return s_CoreLogger; }
    static std::shared_ptr<spdlog::logger>& GetClientLogger() { return s_ClientLogger; }

    // Editor console panel reads from this ring buffer sink to display recent log lines.
    static std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt>& GetRingbufferSink() { return s_RingbufferSink; }

private:
    static std::shared_ptr<spdlog::logger> s_CoreLogger;
    static std::shared_ptr<spdlog::logger> s_ClientLogger;
    static std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> s_RingbufferSink;
};

} // namespace WireFrame

// Core log macros (engine internals)
#define WF_CORE_TRACE(...)    ::WireFrame::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define WF_CORE_INFO(...)     ::WireFrame::Log::GetCoreLogger()->info(__VA_ARGS__)
#define WF_CORE_WARN(...)     ::WireFrame::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define WF_CORE_ERROR(...)    ::WireFrame::Log::GetCoreLogger()->error(__VA_ARGS__)
#define WF_CORE_CRITICAL(...) ::WireFrame::Log::GetCoreLogger()->critical(__VA_ARGS__)

// Client log macros (editor / game code)
#define WF_TRACE(...)         ::WireFrame::Log::GetClientLogger()->trace(__VA_ARGS__)
#define WF_INFO(...)          ::WireFrame::Log::GetClientLogger()->info(__VA_ARGS__)
#define WF_WARN(...)          ::WireFrame::Log::GetClientLogger()->warn(__VA_ARGS__)
#define WF_ERROR(...)         ::WireFrame::Log::GetClientLogger()->error(__VA_ARGS__)
#define WF_CRITICAL(...)      ::WireFrame::Log::GetClientLogger()->critical(__VA_ARGS__)
