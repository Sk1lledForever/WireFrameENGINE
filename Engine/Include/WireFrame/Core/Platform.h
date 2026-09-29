#pragma once

#include "WireFrame/Core/Base.h"

#include <filesystem>

namespace WireFrame::Platform {

// Directory containing the running executable - where the build copies Assets/ (shaders,
// models, scripts), so runtime asset paths don't depend on the working directory.
WF_API std::filesystem::path GetExecutableDirectory();

} // namespace WireFrame::Platform
