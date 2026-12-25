#pragma once

#include "../../desktop/DesktopTypes.hpp"
#include "../../helpers/math/Direction.hpp"

#include <compare>
#include <optional>

namespace State::Workspace::Grid {
    struct SCell {
        int64_t x = 0;
        int64_t y = 0;

        auto    operator<=>(const SCell&) const = default;
    };

    struct SSlide {
        PHLWORKSPACE from;
        PHLWORKSPACE to;
        PHLWINDOWREF draggedWindow;
    };

    std::optional<SCell> coordinates(const PHLWORKSPACE& workspace);
    void                 refreshCells(const PHLMONITOR& monitor);
    PHLWORKSPACE         workspaceAt(const PHLMONITOR& monitor, SCell cell);
    PHLWORKSPACE         ensureWorkspace(const PHLMONITOR& monitor, SCell cell);
    bool                 move(const PHLMONITOR& monitor, Math::eDirection direction);
    const SSlide*        slide(const PHLMONITOR& monitor);
    bool                 onWorkspaceChange(const PHLMONITOR& monitor, const PHLWORKSPACE& target, bool internal);
    void                 cancel(const PHLMONITOR& monitor);
    void                 clear();
}
