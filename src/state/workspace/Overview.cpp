#include "Overview.hpp"

#include "../../animation/AnimationManager.hpp"
#include "../../config/ConfigValue.hpp"
#include "../../config/shared/actions/ConfigActions.hpp"
#include "../../config/shared/animation/AnimationTree.hpp"
#include "../../desktop/state/FocusState.hpp"
#include "../../desktop/state/WindowState.hpp"
#include "../../desktop/view/window/Window.hpp"
#include "../../layout/LayoutManager.hpp"
#include "../../managers/SeatManager.hpp"
#include "../../managers/SessionLockManager.hpp"
#include "../../managers/fullscreen/FullscreenController.hpp"
#include "../../output/Monitor.hpp"
#include "../../pointer/cursor/CursorShapeOverrideController.hpp"
#include "../../protocols/InputCapture.hpp"
#include "../../protocols/core/DataDevice.hpp"
#include "../../render/Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <linux/input-event-codes.h>
#include <ranges>

using namespace State::Workspace;
using namespace Hyprutils::Math;

struct SOverviewState {
    PHLMONITORREF              monitor;
    PHLANIMVAR<float>          zoom;
    PHLANIMVAR<Vector2D>       camera;
    PHLWINDOWREF               dragged;
    Vector2D                   hotspot;
    std::optional<Grid::SCell> pressedCell;
    bool                       open     = false;
    bool                       leftHeld = false;
};

static SOverviewState overview;

static Vector2D       point(Grid::SCell cell) {
    return {sc<double>(cell.x), sc<double>(cell.y)};
}

static void invalidate() {
    if (const auto MONITOR = overview.monitor.lock())
        g_pHyprRenderer->damageMonitor(MONITOR);
}

template <typename T>
static void animate(const PHLANIMVAR<T>& variable, const T& value) {
    static auto PANIMATIONS = CConfigValue<Config::INTEGER>("animations:enabled");
    variable->setConfig(Config::animationTree()->getAnimationPropertyConfig("workspacesGrid"));
    if (*PANIMATIONS && variable->enabled())
        *variable = value;
    else
        variable->setValueAndWarp(value);
}

static float progress() {
    return std::clamp(overview.zoom->value(), 0.F, 1.F);
}

static float previewScale() {
    return std::lerp(1.F, .30F, progress());
}

static Vector2D pitch(const PHLMONITOR& monitor) {
    return monitor->m_transformedSize * (previewScale() + .03F * progress());
}

static CBox cardBox(const PHLMONITOR& monitor, Grid::SCell cell) {
    const auto SIZE = monitor->m_transformedSize * previewScale();
    return {monitor->m_transformedSize / 2.0 + (point(cell) - overview.camera->value()) * pitch(monitor) - SIZE / 2.0, SIZE};
}

static std::optional<Grid::SCell> cellAt(const PHLMONITOR& monitor, const Vector2D& pos) {
    const auto PIXEL = (pos - monitor->m_position) * monitor->m_scale;
    if (!CBox{{}, monitor->m_transformedSize}.containsPoint(PIXEL))
        return std::nullopt;

    const auto        CELL = (overview.camera->value() + (PIXEL - monitor->m_transformedSize / 2.0) / pitch(monitor)).round();
    const Grid::SCell RESULT{sc<int64_t>(CELL.x), sc<int64_t>(CELL.y)};
    return cardBox(monitor, RESULT).containsPoint(PIXEL) ? std::optional{RESULT} : std::nullopt;
}

static PHLWINDOW windowAt(const PHLWORKSPACE& workspace, const Vector2D& pos) {
    const auto FULLSCREEN = Fullscreen::controller()->getFullscreenWindow(workspace);
    PHLWINDOW  tiled;
    for (const auto& window : Desktop::windowState()->windows() | std::views::reverse) {
        if (!Desktop::View::validMapped(window) || window->isHidden() || window->m_workspace != workspace || window->m_ruleApplicator->noScreenShare().valueOrDefault())
            continue;
        if (FULLSCREEN && window != FULLSCREEN && (!window->isFloating() || !window->isAllowedOverFullscreen()))
            continue;
        if (!window->geometricBox(Desktop::View::IGeometric::GEOMETRIC_CURRENT).containsPoint(pos))
            continue;
        if (window->isFloating() && window != FULLSCREEN)
            return window;
        if (!tiled)
            tiled = window;
    }
    return tiled;
}

static void clearPointer() {
    overview.dragged.reset();
    overview.pressedCell.reset();
    overview.leftHeld = false;
    Pointer::Cursor::overrideController->unsetOverride(Pointer::Cursor::CURSOR_OVERRIDE_SPECIAL_ACTION);
}

static void close(Grid::SCell cell) {
    clearPointer();
    overview.open = false;
    animate(overview.camera, point(cell));
    animate(overview.zoom, 0.F);
    invalidate();
}

bool Overview::toggle(const PHLMONITOR& monitor) {
    if (active())
        return cancel();
    if (!monitor || !monitor->enabled() || monitor->isMirror() || g_pSessionLockManager->isSessionLocked() || PROTO::inputCapture->isCaptured() || PROTO::data->dndActive())
        return false;
    const auto CELL = Grid::coordinates(monitor->m_activeWorkspace);
    if (!CELL)
        return false;

    if (!overview.zoom) {
        const auto CONFIG = Config::animationTree()->getAnimationPropertyConfig("workspacesGrid");
        Animation::mgr()->createAnimation(0.F, overview.zoom, CONFIG, AVARDAMAGE_NONE);
        Animation::mgr()->createAnimation(Vector2D{}, overview.camera, CONFIG, AVARDAMAGE_NONE);
        overview.zoom->setUpdateCallback([](auto) { invalidate(); });
        overview.camera->setUpdateCallback([](auto) { invalidate(); });
    }

    if (overview.monitor != monitor)
        dismiss();
    Grid::cancel(monitor);
    g_layoutManager->endDragTarget();
    g_pInputManager->releaseAllMouseButtons();
    g_pInputManager->unconstrainMouse();
    g_pSeatManager->setPointerFocus(nullptr, {});
    overview.monitor = monitor;
    overview.camera->setValueAndWarp(point(*CELL));
    overview.open = true;
    Pointer::Cursor::overrideController->setOverride("left_ptr", Pointer::Cursor::CURSOR_OVERRIDE_SPECIAL_ACTION);
    animate(overview.zoom, 1.F);
    invalidate();
    return true;
}

bool Overview::cancel() {
    const auto MONITOR = overview.monitor.lock();
    if (!active() || !MONITOR)
        return false;
    if (const auto CELL = Grid::coordinates(MONITOR->m_activeWorkspace))
        close(*CELL);
    else
        dismiss();
    g_pInputManager->refocusPointer();
    return true;
}

void Overview::dismiss(const PHLMONITOR& monitor) {
    if (!overview.zoom || !overview.monitor || (monitor && overview.monitor != monitor) || (!overview.open && overview.zoom->goal() == overview.zoom->value()))
        return;
    if (overview.open)
        clearPointer();
    overview.open = false;
    overview.zoom->setValueAndWarp(0.F);
    overview.camera->setValueAndWarp(overview.camera->value());
    invalidate();
    overview.monitor.reset();
}

bool Overview::active() {
    const auto MONITOR = overview.monitor.lock();
    return overview.open && MONITOR && MONITOR->enabled() && !g_pSessionLockManager->isSessionLocked();
}

bool Overview::activeOn(const PHLMONITOR& monitor) {
    return overview.monitor == monitor && active();
}

bool Overview::visibleOn(const PHLMONITOR& monitor) {
    return overview.monitor == monitor && overview.zoom && (overview.open || overview.zoom->isBeingAnimated()) && !g_pSessionLockManager->isSessionLocked();
}

bool Overview::navigate(Math::eDirection direction) {
    if (!active())
        return false;
    if (overview.camera->isBeingAnimated())
        return true;

    Vector2D step;
    switch (direction) {
        case Math::DIRECTION_LEFT: step.x = -1; break;
        case Math::DIRECTION_RIGHT: step.x = 1; break;
        case Math::DIRECTION_UP: step.y = -1; break;
        case Math::DIRECTION_DOWN: step.y = 1; break;
        default: return false;
    }
    animate(overview.camera, overview.camera->goal() + step);
    invalidate();
    return true;
}

bool Overview::pointerMotion() {
    if (!active())
        return false;
    if (overview.dragged)
        invalidate();
    return true;
}

bool Overview::pointerButton(uint32_t button, bool pressed, bool super, const Vector2D& pos) {
    const auto MONITOR = overview.monitor.lock();
    if (!active() || !MONITOR)
        return false;
    if (button != BTN_LEFT)
        return true;

    const auto CELL = cellAt(MONITOR, pos);
    if (pressed) {
        overview.leftHeld = true;
        if (!CELL)
            return true;
        if (!super) {
            overview.pressedCell = CELL;
            return true;
        }
        Grid::refreshCells(MONITOR);
        const auto WORKSPACE = Grid::workspaceAt(MONITOR, *CELL);
        if (!WORKSPACE)
            return true;
        const auto LOCAL = ((pos - MONITOR->m_position) * MONITOR->m_scale - cardBox(MONITOR, *CELL).pos()) / (MONITOR->m_scale * previewScale());
        if (const auto WINDOW = windowAt(WORKSPACE, MONITOR->m_position + LOCAL)) {
            overview.dragged = WINDOW;
            overview.hotspot = MONITOR->m_position + LOCAL - WINDOW->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
            Pointer::Cursor::overrideController->setOverride("grabbing", Pointer::Cursor::CURSOR_OVERRIDE_SPECIAL_ACTION);
            invalidate();
        }
        return true;
    }

    if (!overview.leftHeld)
        return true;
    const auto WINDOW = overview.dragged.lock();
    const bool SELECT = CELL && overview.pressedCell == CELL;
    clearPointer();
    Pointer::Cursor::overrideController->setOverride("left_ptr", Pointer::Cursor::CURSOR_OVERRIDE_SPECIAL_ACTION);
    invalidate();
    if (!CELL || (!SELECT && !Desktop::View::validMapped(WINDOW)))
        return true;
    const auto WORKSPACE = Grid::ensureWorkspace(MONITOR, *CELL);
    if (!WORKSPACE)
        return true;
    if (SELECT) {
        close(*CELL);
        Config::Actions::changeWorkspace(WORKSPACE);
        g_pInputManager->refocusPointer();
    } else if (WINDOW->m_monitor == MONITOR) {
        Config::Actions::moveToWorkspace(WORKSPACE, true, WINDOW);
    }
    WORKSPACE->ready();
    return true;
}

Overview::SScene Overview::scene(const PHLMONITOR& monitor) {
    SScene result;
    result.progress   = progress();
    result.scale      = previewScale();
    const auto CAMERA = overview.camera->value();
    const auto CENTER = CAMERA.floor();
    const CBox VIEWPORT{{}, monitor->m_transformedSize};
    Grid::refreshCells(monitor);
    for (int64_t y = sc<int64_t>(CENTER.y) - 2; y <= sc<int64_t>(CENTER.y) + 2; ++y) {
        for (int64_t x = sc<int64_t>(CENTER.x) - 2; x <= sc<int64_t>(CENTER.x) + 2; ++x) {
            const Grid::SCell CELL{x, y};
            const auto        BOX = cardBox(monitor, CELL);
            if (!VIEWPORT.intersection(BOX).empty())
                result.cards.emplace_back(CELL, BOX, Grid::workspaceAt(monitor, CELL));
        }
    }
    const auto POINTER = g_pInputManager->getMouseCoordsInternal();
    result.dragged     = draggedWindow();
    if (result.dragged) {
        result.hovered         = cellAt(monitor, POINTER);
        const auto ORIGIN      = result.dragged->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT) - monitor->m_position + overview.hotspot;
        result.dragTranslation = ((POINTER - monitor->m_position) - ORIGIN * result.scale) * monitor->m_scale;
    }
    return result;
}

PHLWINDOW Overview::draggedWindow() {
    const auto WINDOW = overview.dragged.lock();
    return Desktop::View::validMapped(WINDOW) && !WINDOW->isHidden() ? WINDOW : nullptr;
}
