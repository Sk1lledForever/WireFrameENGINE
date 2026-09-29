#pragma once

#include <cstdint>
#include <memory>

#if defined(_WIN32)
    #ifdef WF_ENGINE_EXPORTS
        #define WF_API __declspec(dllexport)
    #else
        #define WF_API __declspec(dllimport)
    #endif
#else
    #define WF_API
#endif

#if defined(_MSC_VER)
    #define WF_DEBUGBREAK() __debugbreak()
#elif defined(__clang__)
    #define WF_DEBUGBREAK() __builtin_debugtrap()
#else
    #define WF_DEBUGBREAK()
#endif

namespace WireFrame {

template<typename T>
using Scope = std::unique_ptr<T>;

template<typename T, typename... Args>
constexpr Scope<T> MakeScope(Args&&... args) {
    return std::make_unique<T>(std::forward<Args>(args)...);
}

template<typename T>
using Ref = std::shared_ptr<T>;

template<typename T, typename... Args>
constexpr Ref<T> MakeRef(Args&&... args) {
    return std::make_shared<T>(std::forward<Args>(args)...);
}

} // namespace WireFrame

#define WF_BIT(x) (1u << (x))
