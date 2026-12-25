#include "MonitorScene.hpp"

#include "../Renderer.hpp"
#include "../pass/RectPassElement.hpp"
#include "../pass/RendererHintsPassElement.hpp"
#include "SceneSelection.hpp"
#include "../../desktop/view/window/Window.hpp"
#include "../../desktop/view/window/WindowPresentation.hpp"
#include "../../event/EventBus.hpp"
#include "../../managers/fullscreen/FullscreenController.hpp"
#include "../../output/Monitor.hpp"
#include "../../state/workspace/Overview.hpp"

using namespace Render;
namespace Overview = State::Workspace::Overview;

CMonitorScene::CMonitorScene(PHLMONITORREF monitor) : m_monitor(monitor) {
    ;
}

void CMonitorScene::draw(CRenderContext& ctx, const Time::steady_tp& now) {
    const auto MONITOR = m_monitor.lock();
    if (!MONITOR)
        return;

    if (MONITOR->isMirror()) {
        g_pHyprRenderer->blend(false);
        g_pHyprRenderer->renderMirrored(ctx);
        g_pHyprRenderer->blend(true);
        Event::bus()->m_events.render.stage.emit({RENDER_POST_MIRROR, MONITOR, ctx});
        return;
    }

    const CBox GEOMETRY = {0, 0, sc<int>(MONITOR->m_transformedSize.x), sc<int>(MONITOR->m_transformedSize.y)};
    if (Overview::visibleOn(MONITOR)) {
        drawOverview(ctx, MONITOR, now);
        return;
    }

    g_pHyprRenderer->renderWorkspace(ctx, MONITOR, MONITOR->m_activeWorkspace, now, GEOMETRY);
    g_pHyprRenderer->renderLockscreen(ctx, MONITOR, now, GEOMETRY);

    // Render IME above the lockscreen so it can be used to unlock the session.
    g_pHyprRenderer->renderIME(ctx, MONITOR, now, GEOMETRY);
}

void CMonitorScene::drawOverview(CRenderContext& ctx, const PHLMONITOR& monitor, const Time::steady_tp& now) {
    const auto SCENE = Overview::scene(monitor);
    const CBox VIEWPORT{{}, monitor->m_transformedSize};
    auto&      pass = g_pHyprRenderer->currentPass(ctx);

    // Monitor screencopy reads the composed frame. Normal redaction boxes do not match overview coordinates.
    const bool CAPTURE     = ctx.m_renderingCapture;
    ctx.m_renderingCapture = true;
    const CScopeGuard restoreCapture([&ctx, CAPTURE] { ctx.m_renderingCapture = CAPTURE; });

    const auto drawRect  = [&pass](const CBox& box, const CHyprColor& color) { pass.add(makeUnique<CRectPassElement>(CRectPassElement::SRectData{.box = box, .color = color})); };
    const auto transform = [&pass, &SCENE](const Vector2D& offset) {
        SRenderModifData modifiers;
        modifiers.modifs.emplace_back(SRenderModifData::RMOD_TYPE_SCALE, SCENE.scale);
        modifiers.modifs.emplace_back(SRenderModifData::RMOD_TYPE_TRANSLATE, offset);
        pass.add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{std::move(modifiers)}));
    };
    const auto     resetTransform = [&pass] { pass.add(makeUnique<CRendererHintsPassElement>(CRendererHintsPassElement::SData{SRenderModifData{}})); };

    constexpr auto MODE = eSceneMode::WORKSPACE_OVERVIEW;
    g_pHyprRenderer->renderMonitorBackground(ctx, monitor, now, nullptr, MODE);
    drawRect(VIEWPORT, CHyprColor{0.018, 0.022, 0.035, 0.66 * SCENE.progress});

    for (const auto& card : SCENE.cards) {
        const bool       ACTIVE  = card.workspace && card.workspace == monitor->m_activeWorkspace;
        const bool       HOVERED = SCENE.hovered == card.cell;
        const CHyprColor OUTLINE = HOVERED ? CHyprColor{.68, .82, 1., SCENE.progress} :
            ACTIVE                         ? CHyprColor{.47, .63, .92, .9 * SCENE.progress} :
                                             CHyprColor{.28, .33, .41, .55 * SCENE.progress};
        drawRect(card.box.copy().expand((HOVERED || ACTIVE ? 3.0 : 1.0) * monitor->m_scale), OUTLINE);
        const auto CLIP = card.box.copy().round().intersection(VIEWPORT);
        if (CLIP.empty())
            continue;
        pass.setClip(CLIP);
        transform(card.box.pos());
        g_pHyprRenderer->renderMonitorBackground(ctx, monitor, now, card.workspace, MODE);
        if (card.workspace) {
            if (Fullscreen::controller()->hasFullscreen(card.workspace))
                g_pHyprRenderer->renderWorkspaceWindowsFullscreen(ctx, monitor, card.workspace, now, MODE);
            else
                g_pHyprRenderer->renderWorkspaceWindows(ctx, monitor, card.workspace, now, MODE);
        }
        resetTransform();
        pass.setClip(std::nullopt);
        if (!card.workspace)
            drawRect(card.box, CHyprColor{0.018, 0.022, 0.035, .24 * SCENE.progress});
    }

    if (SCENE.dragged) {
        pass.setClip(VIEWPORT);
        transform(SCENE.dragTranslation);
        g_pHyprRenderer->renderWindow(ctx, SCENE.dragged, monitor, SCENE.dragged->presentation().renderPresentation(MODE), now, true, RENDER_PASS_ALL);
        resetTransform();
        pass.setClip(std::nullopt);
    }
}
