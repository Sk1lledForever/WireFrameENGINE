#include "WireFrame/Core/Log.h"

#include <spdlog/sinks/stdout_color_sinks.h>

namespace WireFrame {

std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
std::shared_ptr<spdlog::logger> Log::s_ClientLogger;
std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> Log::s_RingbufferSink;

void Log::Init() {
    s_RingbufferSink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(1024);
    s_RingbufferSink->set_pattern("%^[%T] %n: %v%$");

    auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    consoleSink->set_pattern("%^[%T] %n: %v%$");

    std::vector<spdlog::sink_ptr> sinks{ consoleSink, s_RingbufferSink };

    s_CoreLogger = std::make_shared<spdlog::logger>("ENGINE", sinks.begin(), sinks.end());
    s_CoreLogger->set_level(spdlog::level::trace);
    spdlog::register_logger(s_CoreLogger);

    s_ClientLogger = std::make_shared<spdlog::logger>("APP", sinks.begin(), sinks.end());
    s_ClientLogger->set_level(spdlog::level::trace);
    spdlog::register_logger(s_ClientLogger);
}

} // namespace WireFrame
