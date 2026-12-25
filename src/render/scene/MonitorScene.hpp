#pragma once

#include "Scene.hpp"
#include "../../desktop/DesktopTypes.hpp"

namespace Render {
    class CMonitorScene : public IScene {
      public:
        explicit CMonitorScene(PHLMONITORREF monitor);

        void draw(CRenderContext& ctx, const Time::steady_tp& now) override;

      private:
        void          drawOverview(CRenderContext& ctx, const PHLMONITOR& monitor, const Time::steady_tp& now);
        PHLMONITORREF m_monitor;
    };
}
