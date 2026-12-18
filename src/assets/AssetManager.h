#pragma once
// Asset access for the game layer. Every sprite and sound lives inside the
// original COSMIC.EXE resource section and is decoded on demand. A mod/override
// directory is consulted first:
//   <mods>/bitmaps/<id>.png|.bmp   replaces RT_BITMAP <id> (may be any resolution;
//                                  it is drawn at the original logical size)
//   <mods>/sounds/<id>.wav         replaces WAVE <id>
#include "assets/Dib.h"
#include "assets/PeResources.h"
#include "assets/Wav.h"
#include "render/Renderer.h"

#include <optional>
#include <string>
#include <unordered_map>

namespace cosmic::assets {

class AssetManager {
public:
    bool Open(std::vector<uint8_t> exeImage, const std::string& overrideDir, render::Renderer* renderer, std::string* error);
    void Close();

    // Returns the (cached) texture for RT_BITMAP `id`. Missing ids yield an empty texture.
    const render::Texture& Bitmap(int id);
    std::optional<Pcm> Sound(int id) const;
    void Unload(int id);
    void UnloadAll();

    const PeResources& Pe() const { return pe_; }

private:
    PeResources pe_;
    std::string overrideDir_;
    render::Renderer* renderer_ = nullptr;
    std::unordered_map<int, render::Texture> textures_;
    render::Texture empty_;
};

} // namespace cosmic::assets
