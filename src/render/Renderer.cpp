#include "render/Renderer.h"

#include "core/Log.h"

#include <algorithm>
#include <cmath>

namespace cosmic::render {

bool Renderer::Init(const Settings& s, const char* title) {
    window_ = SDL_CreateWindow(title, s.windowWidth, s.windowHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window_) {
        LOG_ERROR("SDL_CreateWindow: %s", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window_, kGameWidth / 2, kGameHeight / 2);
    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (!renderer_) {
        LOG_ERROR("SDL_CreateRenderer: %s", SDL_GetError());
        return false;
    }
    LOG_INFO("renderer: %s", SDL_GetRendererName(renderer_));
    ApplyDisplaySettings(s);
    return canvas_ != nullptr;
}

void Renderer::Shutdown() {
    if (canvas_) SDL_DestroyTexture(canvas_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    canvas_ = nullptr;
    renderer_ = nullptr;
    window_ = nullptr;
}

void Renderer::ApplyDisplaySettings(const Settings& s) {
    int k = std::clamp(s.internalScale, 1, 4);
    if (!canvas_ || k != internalScale_) {
        if (canvas_) SDL_DestroyTexture(canvas_);
        internalScale_ = k;
        canvas_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, kGameWidth * k, kGameHeight * k);
        if (!canvas_) {
            LOG_ERROR("canvas texture: %s", SDL_GetError());
            return;
        }
    }
    scale_ = s.scaleMode;
    linear_ = s.linearFilter;
    SDL_SetTextureScaleMode(canvas_, linear_ ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    SetVSync(s.vsync);

    switch (s.displayMode) {
    case DisplayMode::Windowed:
        SDL_SetWindowFullscreen(window_, false);
        SDL_SetWindowBordered(window_, true);
        SDL_SetWindowSize(window_, s.windowWidth, s.windowHeight);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        break;
    case DisplayMode::Borderless:
        SDL_SetWindowFullscreenMode(window_, nullptr); // desktop-resolution fullscreen
        SDL_SetWindowFullscreen(window_, true);
        break;
    case DisplayMode::Exclusive: {
        SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
        const SDL_DisplayMode* desk = SDL_GetDesktopDisplayMode(display);
        int w = s.exclusiveWidth > 0 ? s.exclusiveWidth : (desk ? desk->w : kGameWidth);
        int h = s.exclusiveHeight > 0 ? s.exclusiveHeight : (desk ? desk->h : kGameHeight);
        float hz = s.exclusiveRefresh > 0 ? float(s.exclusiveRefresh) : (desk ? desk->refresh_rate : 0.f);
        SDL_DisplayMode mode{};
        if (SDL_GetClosestFullscreenDisplayMode(display, w, h, hz, true, &mode)) {
            SDL_SetWindowFullscreenMode(window_, &mode);
            LOG_INFO("exclusive mode %dx%d@%.0f", mode.w, mode.h, mode.refresh_rate);
        } else {
            LOG_WARN("no exclusive mode near %dx%d (%s), using desktop", w, h, SDL_GetError());
            SDL_SetWindowFullscreenMode(window_, nullptr);
        }
        SDL_SetWindowFullscreen(window_, true);
        break;
    }
    }
    SDL_SyncWindow(window_);
}

void Renderer::SetVSync(bool on) {
    if (!SDL_SetRenderVSync(renderer_, on ? 1 : 0)) LOG_WARN("vsync change failed: %s", SDL_GetError());
}

Texture Renderer::CreateTexture(int w, int h, const uint32_t* rgba, bool streaming) {
    Texture t;
    t.tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                              streaming ? SDL_TEXTUREACCESS_STREAMING : SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t.tex) {
        LOG_ERROR("CreateTexture %dx%d: %s", w, h, SDL_GetError());
        return t;
    }
    t.w = w;
    t.h = h;
    SDL_SetTextureBlendMode(t.tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t.tex, SDL_SCALEMODE_NEAREST);
    if (rgba) SDL_UpdateTexture(t.tex, nullptr, rgba, w * 4);
    return t;
}

Texture Renderer::CreateTextureScaled(int pw, int ph, int lw, int lh, const uint32_t* rgba) {
    Texture t = CreateTexture(pw, ph, rgba);
    if (t.tex) {
        t.w = lw;
        t.h = lh;
        SDL_SetTextureScaleMode(t.tex, SDL_SCALEMODE_LINEAR);
    }
    return t;
}

void Renderer::UpdateTexture(Texture& t, const uint32_t* rgba) {
    float pw = 0;
    if (t.tex && SDL_GetTextureSize(t.tex, &pw, nullptr)) SDL_UpdateTexture(t.tex, nullptr, rgba, int(pw) * 4);
}

void Renderer::DestroyTexture(Texture& t) {
    if (t.tex) SDL_DestroyTexture(t.tex);
    t = {};
}

void Renderer::BeginFrame() {
    SDL_SetRenderTarget(renderer_, canvas_);
    SDL_SetRenderScale(renderer_, float(internalScale_), float(internalScale_));
}

void Renderer::Clear(uint8_t r, uint8_t g, uint8_t b) {
    SDL_SetRenderDrawColor(renderer_, r, g, b, 255);
    SDL_RenderClear(renderer_);
}

void Renderer::Draw(const Texture& t, float x, float y) {
    if (!t.tex) return;
    // The original truncated float positions with __ftol before blitting.
    SDL_FRect dst{std::trunc(x), std::trunc(y), float(t.w), float(t.h)};
    SDL_RenderTexture(renderer_, t.tex, nullptr, &dst);
}

void Renderer::DrawStretched(const Texture& t, float x, float y, float w, float h) {
    if (!t.tex) return;
    SDL_FRect dst{x, y, w, h};
    SDL_RenderTexture(renderer_, t.tex, nullptr, &dst);
}

void Renderer::FillRect(float x, float y, float w, float h, SDL_Color c) {
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_FRect r{x, y, w, h};
    SDL_RenderFillRect(renderer_, &r);
}

void Renderer::DrawRect(float x, float y, float w, float h, SDL_Color c) {
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_FRect r{x, y, w, h};
    SDL_RenderRect(renderer_, &r);
}

void Renderer::Text(float x, float y, const std::string& s, float scale, SDL_Color c) {
    const float k = scale * float(internalScale_);
    SDL_SetRenderScale(renderer_, k, k);
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_RenderDebugText(renderer_, x / scale, y / scale, s.c_str());
    SDL_SetRenderScale(renderer_, float(internalScale_), float(internalScale_));
}

SDL_FRect Renderer::ComputeDestRect() const {
    int ww = 0, wh = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &ww, &wh);
    if (scale_ == ScaleMode::Stretch) return {0, 0, float(ww), float(wh)};
    float sx = float(ww) / kGameWidth, sy = float(wh) / kGameHeight;
    float k = std::min(sx, sy);
    if (scale_ == ScaleMode::Integer && k >= 1.f) k = std::floor(k);
    float w = kGameWidth * k, h = kGameHeight * k;
    return {std::floor((ww - w) / 2), std::floor((wh - h) / 2), w, h};
}

bool Renderer::SaveCanvasPng(const std::string& path) {
    SDL_Surface* s = SDL_RenderReadPixels(renderer_, nullptr);
    if (!s) return false;
    bool ok = SDL_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}

SDL_FPoint Renderer::WindowToCanvas(float x, float y) const {
    float px = x, py = y;
    SDL_RenderCoordinatesFromWindow(renderer_, x, y, &px, &py);
    SDL_FRect d = ComputeDestRect();
    return {(px - d.x) * kGameWidth / d.w, (py - d.y) * kGameHeight / d.h};
}

void Renderer::EndFrame() {
    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_SetRenderScale(renderer_, 1.f, 1.f);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_FRect dst = ComputeDestRect();
    SDL_RenderTexture(renderer_, canvas_, nullptr, &dst);
    SDL_RenderPresent(renderer_);
}

} // namespace cosmic::render
