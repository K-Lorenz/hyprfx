#pragma once

#include <hyprland/src/render/pass/PassElement.hpp>
#include "globals.hpp"

class CHFXDecoration;

class CHFXPassElement : public IPassElement {
  public:
    struct SHFXData {
        CHFXDecoration*   deco        = nullptr;
        SClosingAnimation* closingAnim = nullptr;
        float              alpha       = 1.0f;
        PHLMONITORREF      pMonitor;
    };

    CHFXPassElement(const SHFXData& data);
    virtual ~CHFXPassElement() = default;

    virtual std::vector<UP<IPassElement>> draw(Render::CRenderContext& ctx);
    virtual bool                needsLiveBlur(Render::CRenderContext& ctx);
    virtual bool                needsPrecomputeBlur(Render::CRenderContext& ctx);
    virtual std::optional<CBox> boundingBox(Render::CRenderContext& ctx);
    virtual const char*         passName() { return "CHFXPassElement"; }
    virtual ePassElementType    type() { return EK_CUSTOM; }

  private:
    SHFXData m_data;

    void renderEffect(Render::CRenderContext& ctx, PHLMONITOR pMonitor, float alpha);
};
