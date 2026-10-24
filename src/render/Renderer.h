#pragma once
// Rendering subsystem. The original drew into a 640x480 DirectDraw back buffer
// (16/24/32 bpp, exclusive fullscreen only) with colour-keyed BltFast calls.
// Here the game renders into a fixed 640x480 canvas texture which is then
// scaled to the window according to the user's display settings.
#include "core/Config.h"

#include <SDL3/SDL.h>

#include <string>

namespace cosmic::render {

inline constexpr int kGameWidth = 640;
inline constexpr int kGameHeight = 480;

struct Texture {
    SDL_Texture* tex = nullptr;
    int w = 0, h = 0; // logical size in 640x480 game pixels (hi-res overrides keep the original size)
    explicit operator bool() const { return tex != nullptr; }
};

class Renderer {
public:
    bool Init(const Settings& s, const char* title);
    void Shutdown();

    void ApplyDisplaySettings(const Settings& s);
    void SetVSync(bool on);

    Texture CreateTexture(int w, int h, const uint32_t* rgba, bool streaming = false);
    Texture CreateTextureScaled(int pixelW, int pixelH, int logicalW, int logicalH, const uint32_t* rgba);
    void UpdateTexture(Texture& t, const uint32_t* rgba);
    void DestroyTexture(Texture& t);

    // Canvas drawing (640x480 game coordinates).
    void BeginFrame();
    void Clear(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0);
    void Draw(const Texture& t, float x, float y);
    void DrawCentered(const Texture& t, float cx, float cy) { Draw(t, cx - float(t.w / 2), cy - float(t.h / 2)); }
    void DrawStretched(const Texture& t, float x, float y, float w, float h);
    void FillRect(float x, float y, float w, float h, SDL_Color c);
    void DrawRect(float x, float y, float w, float h, SDL_Color c);
    void Text(float x, float y, const std::string& s, float scale = 1.f, SDL_Color c = {255, 255, 255, 255});
    void EndFrame(); // scales canvas into the window and presents
    // Saves the game canvas (before scaling) as PNG; call between BeginFrame and EndFrame.
    bool SaveCanvasPng(const std::string& path);

    // Converts a window pixel position to canvas coordinates.
    SDL_FPoint WindowToCanvas(float x, float y) const;

    SDL_Window* Window() const { return window_; }
    SDL_Renderer* Raw() const { return renderer_; }
    int InternalScale() const { return internalScale_; }

private:
    SDL_FRect ComputeDestRect() const;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* canvas_ = nullptr;
    ScaleMode scale_ = ScaleMode::Fit;
    bool linear_ = false;
    int internalScale_ = 1;
};

} // namespace cosmic::render
