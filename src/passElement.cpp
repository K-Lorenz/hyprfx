#include "passElement.hpp"
#include "decoration.hpp"
#include "effects/EffectRegistry.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/gl/GLTexture.hpp>

CHFXPassElement::CHFXPassElement(const CHFXPassElement::SHFXData& data) : m_data(data) {}

std::vector<UP<IPassElement>> CHFXPassElement::draw(Render::CRenderContext& ctx) {
    auto pMonitor = ctx.m_data.pMonitor.lock();
    if (!pMonitor)
        return {};

    renderEffect(ctx, pMonitor, m_data.alpha);
    return {};
}

bool CHFXPassElement::needsLiveBlur(Render::CRenderContext& ctx) {
    return false;
}

bool CHFXPassElement::needsPrecomputeBlur(Render::CRenderContext& ctx) {
    return false;
}

std::optional<CBox> CHFXPassElement::boundingBox(Render::CRenderContext& ctx) {
    Vector2D pos, size;

    if (m_data.closingAnim) {
        pos = m_data.closingAnim->windowPos;
        size = m_data.closingAnim->windowSize;
    } else if (m_data.deco) {
        auto w = m_data.deco->m_pWindow.lock();
        if (!w)
            return std::nullopt;
        pos = w->positionAnimation()->value();
        size = w->sizeAnimation()->value();
    } else {
        return std::nullopt;
    }

    auto pMonitor = m_data.pMonitor.lock();
    if (!pMonitor)
        return std::nullopt;

    return CBox{pos.x - pMonitor->m_position.x,
                pos.y - pMonitor->m_position.y,
                size.x, size.y};
}

void CHFXPassElement::renderEffect(Render::CRenderContext& ctx, PHLMONITOR pMonitor, float alpha) {
    std::string effectName;
    float progress;
    float duration;
    bool isOpening;
    float seed = 0.0f;

    if (m_data.closingAnim) {
        effectName = m_data.closingAnim->effectName;
        progress = m_data.closingAnim->getProgress();
        duration = m_data.closingAnim->duration;
        isOpening = false;
        seed = m_data.closingAnim->seed;
    } else if (m_data.deco) {
        auto PWINDOW = m_data.deco->m_pWindow.lock();
        if (!PWINDOW)
            return;
        effectName = m_data.deco->m_effectName;
        progress = m_data.deco->getProgress();
        duration = m_data.deco->m_fDuration;
        isOpening = !m_data.deco->m_bIsClosing;
        seed = static_cast<float>(PWINDOW->backend().pid());
    } else {
        return;
    }

    auto* effect = EffectRegistry::instance().getEffect(effectName);
    auto* shader = EffectRegistry::instance().getShader(effectName);
    if (!effect || !shader || !shader->program) {
        Log::logger->log(Log::DEBUG, Log::logFnName(), "[HFX] renderEffect: no shader for '{}'", effectName);
        return;
    }

    // Get window texture and geometry
    SP<Render::ITexture> texPtr;
    Vector2D winPos, winSize;

    if (m_data.closingAnim) {
        texPtr = m_data.closingAnim->snapshotTex;
        winPos = m_data.closingAnim->windowPos;
        winSize = m_data.closingAnim->windowSize;
    } else if (m_data.deco) {
        auto w = m_data.deco->m_pWindow.lock();
        if (!w)
            return;
        auto wlSurf = w->wlSurface();
        auto surface = wlSurf ? wlSurf->resource() : nullptr;
        if (surface)
            texPtr = surface->m_current.texture;
        winPos = w->positionAnimation()->value();
        winSize = w->sizeAnimation()->value();
    }

    if (!texPtr || texPtr->m_texID == 0) {
        Log::logger->log(Log::DEBUG, Log::logFnName(), "[HFX] renderEffect: no texture (closing={})", m_data.closingAnim != nullptr);
        return;
    }

    // Calculate window box in monitor-local coordinates
    CBox windowBox = {winPos.x - pMonitor->m_position.x,
                      winPos.y - pMonitor->m_position.y,
                      winSize.x,
                      winSize.y};
    windowBox.scale(pMonitor->m_scale).round();

    // Compute projection matrix
    const auto TRANSFORM = Math::wlTransformToHyprutils(Math::invertTransform(WL_OUTPUT_TRANSFORM_NORMAL));
    Mat3x3 monitorProj = Mat3x3::outputProjection(pMonitor->m_pixelSize, HYPRUTILS_TRANSFORM_NORMAL);
    Mat3x3 matrix      = monitorProj.projectBox(windowBox, TRANSFORM, windowBox.rot);
    Mat3x3 glMatrix    = ctx.m_data.targetProjection.copy().multiply(matrix);

    // Use Hyprland's program tracker to switch shader
    glUseProgram(shader->program);

    // Set projection matrix
    glMatrix.transpose();
    glUniformMatrix3fv(shader->proj, 1, GL_FALSE, glMatrix.getMatrix().data());

    // Bind window texture
    glActiveTexture(GL_TEXTURE0);
    texPtr->bind();
    texPtr->setTexParameter(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    texPtr->setTexParameter(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glUniform1i(shader->tex, 0);

    // Set common uniforms
    glUniform1f(shader->uProgress, progress);
    glUniform1f(shader->uDuration, duration);
    glUniform1i(shader->uForOpening, isOpening ? 1 : 0);
    glUniform2f(shader->uSize, winSize.x * pMonitor->m_scale,
                               winSize.y * pMonitor->m_scale);
    glUniform1f(shader->uPadding, 0.0f);

    // makeSnapshotFB liefert einen Framebuffer in Monitorgröße, das Fenster ist
    // nur ein Ausschnitt davon — ohne das landet der ganze Bildschirm im Fenster.
    if (m_data.closingAnim && texPtr->m_size.x > 0 && texPtr->m_size.y > 0)
        glUniform4f(shader->uTexRect, windowBox.x / texPtr->m_size.x, windowBox.y / texPtr->m_size.y,
                    windowBox.w / texPtr->m_size.x, windowBox.h / texPtr->m_size.y);
    else
        glUniform4f(shader->uTexRect, 0.0f, 0.0f, 1.0f, 1.0f);

    // Set effect-specific uniforms via the effect object
    effect->setUniforms(*shader, PHANDLE, seed);

    // Enable blending
    Render::GL::g_pHyprOpenGL->blend(true);

    // Render using VAO
    glBindVertexArray(shader->vao);

    // Update UV buffer with fullVerts (standard UVs)
    glBindBuffer(GL_ARRAY_BUFFER, shader->vboUV);
    static const float HFX_FULL_VERTS[] = {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f};
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(HFX_FULL_VERTS), HFX_FULL_VERTS);

    // Draw with damage clipping
    for (auto& RECT : ctx.m_data.damage.getRects()) {
        Render::GL::g_pHyprOpenGL->scissor(ctx, &RECT);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    // Clean up GL state
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    texPtr->unbind();
    glUseProgram(0);
    Render::GL::g_pHyprOpenGL->scissor(ctx, nullptr);
}
