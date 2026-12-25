#include "Jeremy.hpp"

#include "../../../Compositor.hpp"

#include <hyprutils/path/Path.hpp>
#include <filesystem>

using namespace Config;
using namespace Config::Supplementary;
using namespace Config::Supplementary::Jeremy;

static bool needsPathRecheck = false;

static std::filesystem::path configPathIn(const std::filesystem::path& base) {
    return base / "mywm" / "mywm.lua";
}

//
void Jeremy::flushCachedCfgPath() {
    needsPathRecheck = true;
}

std::expected<SConfigStateReply, std::string> Jeremy::getMainConfigPath() {
    static bool lastSafeMode = g_pCompositor->m_safeMode;

    static auto getCfgPath = []() -> std::expected<SConfigStateReply, std::string> {
        lastSafeMode     = g_pCompositor->m_safeMode;
        needsPathRecheck = false;

        if (g_pCompositor->m_safeMode)
            return SConfigStateReply{.path = (std::filesystem::path{g_pCompositor->m_instancePath} / "recoverycfg.lua").string(), .type = CONFIG_TYPE_SPECIAL};

        if (!g_pCompositor->m_explicitConfigPath.empty())
            return SConfigStateReply{.path = g_pCompositor->m_explicitConfigPath, .type = CONFIG_TYPE_EXPLICIT};

        if (const auto CFG_ENV = getenv("MYWM_CONFIG"); CFG_ENV)
            return SConfigStateReply{.path = CFG_ENV, .type = CONFIG_TYPE_EXPLICIT};

        std::filesystem::path userPath;
        if (const auto XDG_CONFIG_HOME = Hyprutils::Path::getXdgConfigHome(); XDG_CONFIG_HOME)
            userPath = configPathIn(*XDG_CONFIG_HOME);
        else if (const auto HOME = Hyprutils::Path::getHome(); HOME)
            userPath = configPathIn(*HOME);

        if (!userPath.empty() && std::filesystem::exists(userPath))
            return SConfigStateReply{.path = userPath.string(), .type = CONFIG_TYPE_REGULAR};

        if (const auto CONFIG_DIRS = Hyprutils::Path::getXdgConfigDirs(); CONFIG_DIRS) {
            for (const auto& dir : *CONFIG_DIRS) {
                const auto PATH = configPathIn(dir);
                if (std::filesystem::path{dir}.is_absolute() && std::filesystem::exists(PATH))
                    return SConfigStateReply{.path = PATH.string(), .type = CONFIG_TYPE_REGULAR};
            }
        }

        if (const auto PATH = configPathIn("/etc/xdg"); std::filesystem::exists(PATH))
            return SConfigStateReply{.path = PATH.string(), .type = CONFIG_TYPE_REGULAR};

        if (!userPath.empty())
            return SConfigStateReply{.path = userPath.string(), .type = CONFIG_TYPE_REGULAR};

        return std::unexpected("Neither HOME nor XDG_CONFIG_HOME are set in the environment. Could not find MyWM config in XDG_CONFIG_DIRS or /etc/xdg.");
    };
    static auto CONFIG_PATH = getCfgPath();

    if (lastSafeMode != g_pCompositor->m_safeMode || needsPathRecheck)
        CONFIG_PATH = getCfgPath();

    return CONFIG_PATH;
}
