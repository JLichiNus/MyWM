#include "Grid.hpp"

#include "Overview.hpp"
#include "State.hpp"
#include "../../animation/AnimationManager.hpp"
#include "../../config/ConfigValue.hpp"
#include "../../config/shared/actions/ConfigActions.hpp"
#include "../../config/shared/animation/AnimationTree.hpp"
#include "../../config/shared/workspace/WorkspaceRuleManager.hpp"
#include "../../desktop/state/FocusState.hpp"
#include "../../layout/LayoutManager.hpp"
#include "../../managers/eventLoop/EventLoopManager.hpp"
#include "../../managers/input/UnifiedWorkspaceSwipeGesture.hpp"
#include "../../output/Monitor.hpp"
#include "../../render/Renderer.hpp"

#include <algorithm>
#include <map>
#include <unordered_map>

using namespace State::Workspace;

struct SGridCell {
    std::string                                      address;
    PHLWORKSPACEREF                                  workspace;
    std::optional<::Workspace::WorkspaceIDContainer> numbered;
};

struct SWorkspaceGrid {
    std::map<Grid::SCell, SGridCell> cells;
    Grid::SSlide                     slide;
    PHLANIMVAR<float>                progress;
    size_t                           transition           = 0;
    bool                             forceRenderingWasSet = false;
    bool                             activating           = false;
};

static std::unordered_map<std::string, SWorkspaceGrid> grids;
static std::string                                     numberedRowOwner;

static Grid::SCell                                     stepFor(Math::eDirection direction) {
    switch (direction) {
        case Math::DIRECTION_LEFT: return {-1, 0};
        case Math::DIRECTION_RIGHT: return {1, 0};
        case Math::DIRECTION_UP: return {0, -1};
        case Math::DIRECTION_DOWN: return {0, 1};
        default: return {};
    }
}

static Grid::SCell cellFor(SWorkspaceGrid& grid, const PHLWORKSPACE& workspace) {
    const auto ID = workspace->numberedID();
    if (ID == 1)
        numberedRowOwner = workspace->m_monitor->m_name;

    const auto CELL = std::ranges::find_if(
        grid.cells, [&](const auto& entry) { return entry.second.workspace == workspace || (!entry.second.workspace && entry.second.address == workspace->addressableName()); });
    if (CELL != grid.cells.end()) {
        CELL->second = {workspace->addressableName(), workspace, ID};
        return CELL->first;
    }

    Grid::SCell cell{0, 1};
    if (ID && !grid.cells.contains({sc<int64_t>(*ID) - 1, 0}))
        cell = {sc<int64_t>(*ID) - 1, 0};
    else {
        while (grid.cells.contains(cell))
            ++cell.x;
    }

    grid.cells.emplace(cell, SGridCell{workspace->addressableName(), workspace, ID});
    return cell;
}

std::optional<Grid::SCell> Grid::coordinates(const PHLWORKSPACE& workspace) {
    if (!workspace || workspace->type() == ::Workspace::eWorkspaceType::SPECIAL)
        return std::nullopt;

    const auto MONITOR = workspace->m_monitor.lock();
    if (!MONITOR)
        return std::nullopt;

    return cellFor(grids[MONITOR->m_name], workspace);
}

void Grid::refreshCells(const PHLMONITOR& monitor) {
    auto& grid = grids[monitor->m_name];
    for (const auto& workspace : state()->workspaces()) {
        if (workspace->m_monitor == monitor && workspace->type() != ::Workspace::eWorkspaceType::SPECIAL)
            cellFor(grid, workspace.lock());
    }
}

PHLWORKSPACE Grid::workspaceAt(const PHLMONITOR& monitor, SCell cell) {
    const auto& grid = grids[monitor->m_name];
    const auto  SLOT = grid.cells.find(cell);
    if (SLOT != grid.cells.end()) {
        const auto LIVE = SLOT->second.workspace.lock();
        if (LIVE && LIVE->m_monitor == monitor)
            return LIVE;

        const auto EXISTING = state()->query().address(SLOT->second.address).run();
        if (EXISTING && EXISTING->m_monitor == monitor)
            return EXISTING;
    }
    return nullptr;
}

PHLWORKSPACE Grid::ensureWorkspace(const PHLMONITOR& monitor, SCell cell) {
    refreshCells(monitor);
    if (const auto EXISTING = workspaceAt(monitor, cell))
        return EXISTING;

    auto&      grid = grids[monitor->m_name];
    const auto SLOT = grid.cells.find(cell);
    // The monitor owning workspace 1 gets the familiar numbered row. Explicit
    // workspace rules and desks already on another monitor keep their ownership.
    const auto SAVED_ID = SLOT == grid.cells.end() ? std::nullopt : SLOT->second.numbered;
    if (SAVED_ID || (cell.y == 0 && cell.x >= 0 && cell.x < 10)) {
        const auto ID    = ::Workspace::SWorkspaceNumberedID{SAVED_ID.value_or(sc<uint32_t>(cell.x + 1))};
        const auto BOUND = Config::workspaceRuleMgr()->getBoundMonitorStringForWS(std::to_string(ID.value));
        if (!state()->query().numbered(ID).run() && (BOUND.empty() ? SAVED_ID.has_value() || numberedRowOwner == monitor->m_name : monitor->matchesStaticSelector(BOUND))) {
            if (const auto WS = state()->createNumbered(ID, monitor)) {
                grid.cells[cell] = {WS->addressableName(), WS, ID.value};
                return WS;
            }
        }
    }

    const auto BASE = std::format("grid:{}:{}:{}", monitor->m_name, cell.x, cell.y);
    auto       name = BASE;
    // A workspace explicitly moved to another monitor keeps its windows and
    // address. A new cell on the original monitor must get a distinct address.
    for (size_t suffix = 2; state()->query().address(name).run(); ++suffix)
        name = std::format("{}:{}", BASE, suffix);

    const auto WS = state()->createNamed(name, monitor, std::format("({}, {})", cell.x, cell.y));
    if (WS && WS->m_monitor == monitor) {
        grid.cells[cell] = {WS->addressableName(), WS};
        return WS;
    }
    if (WS)
        WS->ready();
    return nullptr;
}

static void finishSlide(SWorkspaceGrid& grid) {
    if (!grid.slide.from)
        return;

    ++grid.transition;
    grid.progress->resetAllCallbacks();
    grid.progress->setValueAndWarp(0.F);
    grid.slide.from->m_renderOffset->setValueAndWarp({});
    grid.slide.from->m_alpha->setValueAndWarp(grid.slide.from->visible() ? 1.F : 0.F);
    grid.slide.from->m_forceRendering = grid.forceRenderingWasSet;
    grid.slide.to->m_renderOffset->setValueAndWarp({});
    grid.slide = {};
}

bool Grid::move(const PHLMONITOR& monitor, Math::eDirection direction) {
    if (Overview::navigate(direction))
        return true;

    const auto STEP = stepFor(direction);
    if (!monitor || !monitor->enabled() || !monitor->m_activeWorkspace || STEP == SCell{})
        return false;

    auto& grid = grids[monitor->m_name];
    // Consume directional input during the slide.
    if (grid.slide.from)
        return true;

    if (g_pUnifiedWorkspaceSwipe->isGestureInProgress())
        g_pUnifiedWorkspaceSwipe->cancel();

    const auto        FROM = monitor->m_activeWorkspace;
    const auto        CELL = cellFor(grid, FROM);
    const Grid::SCell TARGET{CELL.x + STEP.x, CELL.y + STEP.y};
    const auto        TO = ensureWorkspace(monitor, TARGET);
    if (!TO || TO == FROM)
        return false;

    const auto& DRAG      = g_layoutManager->dragController();
    const bool  KEEP_DRAG = DRAG->prepareGridMove(monitor);

    if (!grid.progress)
        Animation::mgr()->createAnimation(0.F, grid.progress, Config::animationTree()->getAnimationPropertyConfig("workspacesGrid"), AVARDAMAGE_NONE);

    FROM->m_alpha->setValueAndWarp(1.F);
    TO->m_alpha->setValueAndWarp(1.F);
    FROM->m_renderOffset->setValueAndWarp({});
    TO->m_renderOffset->setValueAndWarp({});
    grid.forceRenderingWasSet = FROM->m_forceRendering;
    FROM->m_forceRendering    = true;
    grid.slide                = {FROM, TO, KEEP_DRAG ? DRAG->gridDraggedWindow() : nullptr};

    const auto applyProgress = [weak = PHLMONITORREF{monitor}, direction = Vector2D{sc<double>(STEP.x), sc<double>(STEP.y)}](float value) {
        const auto MONITOR = weak.lock();
        if (!MONITOR)
            return;

        const auto GRID = grids.find(MONITOR->m_name);
        if (GRID == grids.end() || !GRID->second.slide.from)
            return;

        const auto& slide    = GRID->second.slide;
        const auto  PROGRESS = std::clamp(value, 0.F, 1.F);
        // Round the shared displacement once so both cells meet on the same pixel.
        const auto TRAVEL                   = direction * (MONITOR->m_transformedSize * PROGRESS).round() / MONITOR->m_scale;
        const auto DISTANCE                 = direction * MONITOR->m_transformedSize / MONITOR->m_scale;
        slide.from->m_renderOffset->value() = -TRAVEL;
        slide.to->m_renderOffset->value()   = DISTANCE - TRAVEL;
        g_pHyprRenderer->damageMonitor(MONITOR);
    };
    applyProgress(0.F);

    grid.activating = true;
    if (Desktop::focusState()->monitor() == monitor)
        Config::Actions::changeWorkspace(TO, KEEP_DRAG);
    else {
        static auto PHIDESPECIAL = CConfigValue<Config::INTEGER>("binds:hide_special_on_workspace_change");
        if (*PHIDESPECIAL)
            monitor->setSpecialWorkspace(nullptr, true);
        monitor->changeWorkspace(TO, false, true, true, KEEP_DRAG);
    }
    grid.activating = false;
    TO->ready();
    if (!grid.slide.from)
        return true;

    static auto PANIMATIONS = CConfigValue<Config::INTEGER>("animations:enabled");
    const auto  WORKSPACES  = Config::animationTree()->getAnimationPropertyConfig("workspaces");
    grid.progress->setConfig(Config::animationTree()->getAnimationPropertyConfig("workspacesGrid"));
    if (!*PANIMATIONS || WORKSPACES->pValues->internalEnabled == 0 || !grid.progress->enabled()) {
        finishSlide(grid);
        g_pHyprRenderer->damageMonitor(monitor);
        return true;
    }

    const auto TRANSITION = ++grid.transition;
    grid.progress->setUpdateCallback([&grid, applyProgress](auto) { applyProgress(grid.progress->value()); });
    *grid.progress = 1.F;
    grid.progress->setCallbackOnEnd([weak = PHLMONITORREF{monitor}, TRANSITION](auto) {
        g_pEventLoopManager->doLater([weak, TRANSITION] {
            const auto MONITOR = weak.lock();
            if (!MONITOR)
                return;

            const auto GRID = grids.find(MONITOR->m_name);
            if (GRID == grids.end() || GRID->second.transition != TRANSITION)
                return;

            finishSlide(GRID->second);
            g_pHyprRenderer->damageMonitor(MONITOR);
        });
    });
    return true;
}

const Grid::SSlide* Grid::slide(const PHLMONITOR& monitor) {
    if (!monitor)
        return nullptr;

    const auto GRID = grids.find(monitor->m_name);
    if (GRID == grids.end())
        return nullptr;

    const auto& slide = GRID->second.slide;
    return slide.from && slide.from->m_monitor == monitor && slide.to == monitor->m_activeWorkspace ? &slide : nullptr;
}

bool Grid::onWorkspaceChange(const PHLMONITOR& monitor, const PHLWORKSPACE& target, bool internal) {
    const auto GRID = grids.find(monitor->m_name);
    if (GRID == grids.end())
        return false;

    if (!internal && GRID->second.activating && GRID->second.slide.to == target)
        return true;

    cancel(monitor);
    return false;
}

void Grid::cancel(const PHLMONITOR& monitor) {
    if (!monitor)
        return;

    const auto GRID = grids.find(monitor->m_name);
    if (GRID == grids.end())
        return;

    finishSlide(GRID->second);
}

void Grid::clear() {
    for (auto& [_, grid] : grids)
        finishSlide(grid);
    grids.clear();
    numberedRowOwner.clear();
}
