#pragma once

#include "WireFrame/Core/Base.h"

#include <sol/sol.hpp>
#include <string>

namespace WireFrame {

// Embeds a Lua VM (via sol2) for gameplay scripting. This covers the common case - fast
// hot-reloadable gameplay logic bound to entities. Anything a script can't reach (custom
// render passes, new engine subsystems, perf-critical systems) is written as a native C++
// module and hot-reloaded as a DLL instead; see Docs/Scripting for the split. Bind additional
// engine systems to Lua by extending RegisterBindings().
class WF_API LuaScriptEngine {
public:
    void Init();
    void Shutdown();

    // Executes a .lua file. Errors are logged and the call returns false rather than throwing,
    // so a broken gameplay script can't take down the editor/game.
    bool ExecuteFile(const std::string& path);
    bool ExecuteString(const std::string& code);

    sol::state& GetState() { return m_Lua; }

private:
    void RegisterBindings();

    sol::state m_Lua;
};

} // namespace WireFrame
