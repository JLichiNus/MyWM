#pragma once

#include "Grid.hpp"

#include <hyprutils/math/Box.hpp>
#include <vector>

namespace State::Workspace::Overview {
    struct SCard {
        Grid::SCell           cell;
        Hyprutils::Math::CBox box; // output pixels
        PHLWORKSPACE          workspace;
    };

    struct SScene {
        float                      progress = 0.F;
        float                      scale    = 1.F;
        std::vector<SCard>         cards;
        PHLWINDOW                  dragged;
        Hyprutils::Math::Vector2D  dragTranslation;
        std::optional<Grid::SCell> hovered;
    };

    bool      toggle(const PHLMONITOR& monitor);
    bool      cancel();
    void      dismiss(const PHLMONITOR& monitor = {});
    bool      active();
    bool      activeOn(const PHLMONITOR& monitor);
    bool      visibleOn(const PHLMONITOR& monitor);
    bool      navigate(Math::eDirection direction);
    bool      pointerMotion();
    bool      pointerButton(uint32_t button, bool pressed, bool super, const Hyprutils::Math::Vector2D& pos);
    SScene    scene(const PHLMONITOR& monitor);
    PHLWINDOW draggedWindow();
}
