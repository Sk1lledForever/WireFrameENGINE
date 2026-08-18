#pragma once

#include <sol/sol.hpp>
#include <string>

namespace WireFrame {

// Attaches a Lua script file to an entity. LuaScriptEngine loads scriptPath, and if the script
// defines on_create/on_update(dt)/on_destroy functions the scene's script system calls them
// each frame with `entity` bound as a global (see LuaScriptEngine::RegisterBindings).
struct ScriptComponent {
    std::string scriptPath;
    sol::table instance; // populated at scene-play time; empty otherwise
};

} // namespace WireFrame
