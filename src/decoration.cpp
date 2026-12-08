#include "decoration.hpp"
#include "passElement.hpp"
#include "effects/EffectRegistry.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/render/Renderer.hpp>

CHFXDecoration::CHFXDecoration(PHLWINDOW pWindow, bool isClosing)
    : IHyprWindowDecoration(pWindow), m_pWindow(pWindow), m_bIsClosing(isClosing) {

    m_startTime = std::chrono::steady_clock::now();

    if (isClosing)
        m_effectName = g_config.closeEffect->value();
    else
        m_effectName = g_config.openEffect->value();

    m_fDuration = static_cast<float>(g_config.duration->value());

    if (m_fDuration <= 0.0f)
        m_fDuration = 1.0f;
}

CHFXDecoration::~CHFXDecoration() {
    damageEntire();
}

float CHFXDecoration::getProgress() const {
    auto now = std::chrono::steady_clock::now();
    float elapsed = std::chrono::duration<float>(now - m_startTime).count();
    return std::clamp(elapsed / m_fDuration, 0.0f, 1.0f);
}

SDecorationPositioningInfo CHFXDecoration::getPositioningInfo() {
    return {DECORATION_POSITION_ABSOLUTE};
}

void CHFXDecoration::onPositioningReply(const SDecorationPositioningReply& reply) {
    // ignored
}

void CHFXDecoration::draw(Render::CRenderContext& ctx, PHLMONITOR pMonitor, const float& a, const Render::SWindowRenderPresentation& presentation) {
    const auto PWINDOW = m_pWindow.lock();
    if (!PWINDOW || m_effectName.empty() || !EffectRegistry::instance().hasEffect(m_effectName))
        return;

    float progress = getProgress();

    if (progress >= 1.0f) {
        m_bDone = true;
        return;
    }

    auto data = CHFXPassElement::SHFXData{};
    data.deco = this;
    data.alpha = a;
    data.pMonitor = pMonitor;
    g_pHyprRenderer->addPassElement(ctx, makeUnique<CHFXPassElement>(data));

    damageEntire();
}

eDecorationType CHFXDecoration::getDecorationType() {
    return DECORATION_CUSTOM;
}

void CHFXDecoration::updateWindow(PHLWINDOW pWindow) {
    if (!m_bDone)
        damageEntire();
}

void CHFXDecoration::damageEntire() {
    const auto PWINDOW = m_pWindow.lock();
    if (!PWINDOW)
        return;

    CBox dm = {PWINDOW->positionAnimation()->value().x, PWINDOW->positionAnimation()->value().y,
               PWINDOW->sizeAnimation()->value().x, PWINDOW->sizeAnimation()->value().y};
    g_pHyprRenderer->damageBox(dm);
}

eDecorationLayer CHFXDecoration::getDecorationLayer() {
    return DECORATION_LAYER_OVERLAY;
}

std::string CHFXDecoration::getDisplayName() {
    return "HFXEffect";
}
