#include "WireFrame/Scripting/LuaScriptEngine.h"
#include "WireFrame/Core/Log.h"

#include <glm/glm.hpp>

namespace WireFrame {

void LuaScriptEngine::Init() {
    m_Lua.open_libraries(
        sol::lib::base, sol::lib::package, sol::lib::math,
        sol::lib::string, sol::lib::table, sol::lib::os);

    RegisterBindings();
    WF_CORE_INFO("Lua script engine initialized");
}

void LuaScriptEngine::Shutdown() {
    m_Lua = sol::state();
}

void LuaScriptEngine::RegisterBindings() {
    sol::table log = m_Lua.create_named_table("log");
    log.set_function("info", [](const std::string& msg) { WF_INFO("[Lua] {0}", msg); });
    log.set_function("warn", [](const std::string& msg) { WF_WARN("[Lua] {0}", msg); });
    log.set_function("error", [](const std::string& msg) { WF_ERROR("[Lua] {0}", msg); });

    m_Lua.new_usertype<glm::vec3>("Vector3",
        sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),
        "x", &glm::vec3::x,
        "y", &glm::vec3::y,
        "z", &glm::vec3::z,
        sol::meta_function::addition, [](const glm::vec3& a, const glm::vec3& b) { return a + b; },
        sol::meta_function::subtraction, [](const glm::vec3& a, const glm::vec3& b) { return a - b; },
        sol::meta_function::multiplication, [](const glm::vec3& a, float s) { return a * s; }
    );
}

bool LuaScriptEngine::ExecuteFile(const std::string& path) {
    sol::protected_function_result result = m_Lua.safe_script_file(path, sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error err = result;
        WF_ERROR("Lua script error in '{0}': {1}", path, err.what());
        return false;
    }
    return true;
}

bool LuaScriptEngine::ExecuteString(const std::string& code) {
    sol::protected_function_result result = m_Lua.safe_script(code, sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error err = result;
        WF_ERROR("Lua script error: {0}", err.what());
        return false;
    }
    return true;
}

} // namespace WireFrame
