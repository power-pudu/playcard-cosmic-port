#include "assets/AssetManager.h"

#include "assets/Dib.h"
#include "core/Log.h"

#include <SDL3/SDL.h>

#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace cosmic::assets {

namespace {
std::optional<std::vector<uint8_t>> ReadAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return std::nullopt;
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// Loads a PNG/BMP override through SDL and converts it to RGBA32.
std::optional<Image> LoadOverrideImage(const fs::path& p, bool* hasAlpha) {
    SDL_Surface* s = nullptr;
    const auto ext = p.extension().string();
    if (ext == ".png") s = SDL_LoadPNG(p.string().c_str());
    else s = SDL_LoadBMP(p.string().c_str());
    if (!s) {
        LOG_WARN("override %s: %s", p.string().c_str(), SDL_GetError());
        return std::nullopt;
    }
    *hasAlpha = SDL_ISPIXELFORMAT_ALPHA(s->format);
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) return std::nullopt;
    Image img;
    img.width = c->w;
    img.height = c->h;
    img.rgba.resize(size_t(c->w) * c->h);
    for (int y = 0; y < c->h; ++y)
        std::memcpy(&img.rgba[size_t(y) * c->w], static_cast<uint8_t*>(c->pixels) + size_t(y) * c->pitch, size_t(c->w) * 4);
    SDL_DestroySurface(c);
    return img;
}
} // namespace

bool AssetManager::Open(std::vector<uint8_t> exe, const std::string& overrideDir, render::Renderer* r, std::string* error) {
    renderer_ = r;
    overrideDir_ = overrideDir;
    if (!pe_.OpenMemory(std::move(exe), error)) return false;
    if (!pe_.Find(ResType::Numeric(RT_BITMAP), 114) || !pe_.Find(ResType::Named("WAVE"), 556)) {
        if (error) *error = "this executable does not look like Cosmic (missing expected resources)";
        return false;
    }
    if (!overrideDir_.empty()) LOG_INFO("asset overrides from %s", overrideDir_.c_str());
    return true;
}

void AssetManager::Close() {
    UnloadAll();
}

const render::Texture& AssetManager::Bitmap(int id) {
    if (auto it = textures_.find(id); it != textures_.end()) return it->second;

    auto res = pe_.Find(ResType::Numeric(RT_BITMAP), uint32_t(id));
    std::optional<Image> original = res ? DecodeDib(*res) : std::nullopt;

    render::Texture tex;
    if (!overrideDir_.empty()) {
        for (const char* ext : {".png", ".bmp"}) {
            fs::path p = fs::path(overrideDir_) / "bitmaps" / (std::to_string(id) + ext);
            std::error_code ec;
            if (!fs::exists(p, ec)) continue;
            bool alpha = false;
            if (auto img = LoadOverrideImage(p, &alpha)) {
                if (!alpha) ApplyOriginalColorKey(*img, id);
                int lw = original ? original->width : img->width;
                int lh = original ? original->height : img->height;
                tex = renderer_->CreateTextureScaled(img->width, img->height, lw, lh, img->rgba.data());
                LOG_DEBUG("bitmap %d overridden by %s (%dx%d)", id, p.string().c_str(), img->width, img->height);
            }
            break;
        }
    }
    if (!tex && original) {
        ApplyOriginalColorKey(*original, id);
        tex = renderer_->CreateTexture(original->width, original->height, original->rgba.data());
    }
    if (!tex) LOG_WARN("bitmap %d not found", id);
    return textures_.emplace(id, tex).first->second;
}

std::optional<Pcm> AssetManager::Sound(int id) const {
    if (!overrideDir_.empty()) {
        fs::path p = fs::path(overrideDir_) / "sounds" / (std::to_string(id) + ".wav");
        std::error_code ec;
        if (fs::exists(p, ec)) {
            if (auto bytes = ReadAll(p)) {
                if (auto pcm = DecodeWav(*bytes)) return pcm;
                LOG_WARN("override %s is not 8/16-bit PCM, ignoring", p.string().c_str());
            }
        }
    }
    auto res = pe_.Find(ResType::Named("WAVE"), uint32_t(id));
    if (!res) return std::nullopt;
    return DecodeWav(*res);
}

void AssetManager::Unload(int id) {
    if (auto it = textures_.find(id); it != textures_.end()) {
        renderer_->DestroyTexture(it->second);
        textures_.erase(it);
    }
}

void AssetManager::UnloadAll() {
    for (auto& [id, t] : textures_) renderer_->DestroyTexture(t);
    textures_.clear();
}

} // namespace cosmic::assets
