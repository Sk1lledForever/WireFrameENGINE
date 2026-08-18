#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/Core/Log.h"

#ifdef WF_DEBUG
    #define WF_ENABLE_ASSERTS
#endif

#ifdef WF_ENABLE_ASSERTS
    #define WF_ASSERT(condition, ...)                                   \
        do {                                                            \
            if (!(condition)) {                                         \
                WF_CORE_CRITICAL("Assertion Failed: {0}", __VA_ARGS__); \
                WF_DEBUGBREAK();                                        \
            }                                                           \
        } while (0)
#else
    #define WF_ASSERT(condition, ...)
#endif
