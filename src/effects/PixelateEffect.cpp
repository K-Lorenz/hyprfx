#include "EffectRegistry.hpp"

static const std::string PIXELATE_FRAG = R"#(
uniform float uPixelSize;
uniform float uNoise;

void main() {
    float progress = uForOpening ? 1.0 - uProgress : uProgress;

    float pixelSize = ceil(uPixelSize * progress + 1.0);
    vec2 pixelGrid = vec2(pixelSize) / uSize;
    vec2 texcoord = iTexCoord.st - mod(iTexCoord.st, pixelGrid) + pixelGrid * 0.5;
    vec4 oColor = getInputColor(texcoord);

    float random = simplex2DFractal(texcoord * uNoise * uSize / 1000.0) * 1.5 - 0.25;
    if (progress > random) {
        oColor.a *= max(0.0, 1.0 - (progress - random) * 20.0);
    }

    setOutputColor(oColor);
}
)#";

static SP<Config::Values::CFloatValue> g_pixelSize, g_pixelNoise;

class PixelateEffect : public IEffect {
  public:
    std::string name() const override { return "pixelate"; }
    std::string fragmentSource() const override { return PIXELATE_FRAG; }

    void registerConfig(HANDLE handle) const override {
        g_pixelSize  = makeShared<Config::Values::CFloatValue>("plugin:hfx:pixelate_pixel_size", "pixel size", 40.0F);
        g_pixelNoise = makeShared<Config::Values::CFloatValue>("plugin:hfx:pixelate_noise", "noise amount", 0.5F);
        HyprlandAPI::addConfigValueV2(handle, g_pixelSize);
        HyprlandAPI::addConfigValueV2(handle, g_pixelNoise);
    }

    std::vector<std::string> uniformNames() const override {
        return {"uPixelSize", "uNoise"};
    }

    void setUniforms(const SHFXShader& shader, HANDLE handle, float seed) const override {
        glUniform1f(shader.uniforms.at("uPixelSize"), static_cast<float>(g_pixelSize->value()));
        glUniform1f(shader.uniforms.at("uNoise"), static_cast<float>(g_pixelNoise->value()));
    }
};

static bool _pixelateReg = [] {
    EffectRegistry::instance().registerEffect(std::make_unique<PixelateEffect>());
    return true;
}();
