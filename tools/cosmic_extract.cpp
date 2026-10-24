// cosmic-extract: dumps every resource embedded in COSMIC.EXE (and optionally the
// frames of INTRO.AVI) into plain files so they can be inspected, edited and
// dropped back in through the override directory.
//
//   cosmic-extract <path/to/cosmic.exe> <output-dir> [--intro <intro.avi>] [--keyed] [--raw]
//
//   bitmaps/<id>.png   RGBA PNG (with --keyed, transparency is applied exactly as
//                      the game renders it)
//   bitmaps/<id>.bmp   original DIB re-wrapped as a .bmp (with --raw)
//   sounds/<id>.wav    original RIFF/WAVE data, byte-for-byte
//   intro/<n>.png      decoded intro frames (with --intro)
//   manifest.txt       id, type, dimensions / format of each resource
#include "assets/Avi.h"
#include "assets/Cinepak.h"
#include "assets/Dib.h"
#include "assets/PeResources.h"
#include "assets/PngWriter.h"
#include "assets/Wav.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace cosmic::assets;

static int Usage() {
    std::fprintf(stderr, "usage: cosmic-extract <cosmic.exe> <output-dir> [--intro <intro.avi>] [--keyed] [--raw]\n");
    return 2;
}

int main(int argc, char** argv) {
    if (argc < 3) return Usage();
    std::string exe = argv[1], outDir = argv[2], intro;
    bool keyed = false, raw = false;
    for (int i = 3; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--keyed") keyed = true;
        else if (a == "--raw") raw = true;
        else if (a == "--intro" && i + 1 < argc) intro = argv[++i];
        else return Usage();
    }

    PeResources pe;
    std::string err;
    if (!pe.Open(exe, &err)) {
        std::fprintf(stderr, "error: %s: %s\n", exe.c_str(), err.c_str());
        return 1;
    }
    fs::create_directories(fs::path(outDir) / "bitmaps");
    fs::create_directories(fs::path(outDir) / "sounds");
    std::ofstream manifest(fs::path(outDir) / "manifest.txt");
    manifest << "# id\ttype\tinfo\n";

    int nBmp = 0, nWav = 0, nFail = 0;
    for (const auto& e : pe.Entries()) {
        auto data = pe.Data(e);
        if (e.type == ResType::Numeric(RT_BITMAP)) {
            auto img = DecodeDib(data);
            if (!img) { ++nFail; manifest << e.id << "\tBITMAP\tUNSUPPORTED\n"; continue; }
            if (keyed) ApplyOriginalColorKey(*img, int(e.id));
            std::string base = (fs::path(outDir) / "bitmaps" / std::to_string(e.id)).string();
            WriteFile(base + ".png", EncodePng(img->width, img->height, img->rgba));
            if (raw) WriteFile(base + ".bmp", WrapDibAsBmpFile(data));
            manifest << e.id << "\tBITMAP\t" << img->width << "x" << img->height << "\n";
            ++nBmp;
        } else if (e.type == ResType::Named("WAVE")) {
            std::string path = (fs::path(outDir) / "sounds" / (std::to_string(e.id) + ".wav")).string();
            WriteFile(path, std::vector<uint8_t>(data.begin(), data.end()));
            auto pcm = DecodeWav(data);
            manifest << e.id << "\tWAVE\t";
            if (pcm) manifest << pcm->sampleRate << "Hz " << pcm->channels << "ch " << pcm->Seconds() << "s\n";
            else manifest << "UNSUPPORTED\n";
            ++nWav;
        }
    }
    std::printf("extracted %d bitmaps, %d sounds (%d failed)\n", nBmp, nWav, nFail);

    if (!intro.empty()) {
        std::ifstream f(intro, std::ios::binary);
        std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        AviVideo avi;
        if (!ParseAvi(buf, avi, &err)) {
            std::fprintf(stderr, "error: %s: %s\n", intro.c_str(), err.c_str());
            return 1;
        }
        if (std::string(avi.fourcc) != "cvid") {
            std::fprintf(stderr, "error: unsupported intro codec '%s'\n", avi.fourcc);
            return 1;
        }
        fs::create_directories(fs::path(outDir) / "intro");
        CinepakDecoder dec(avi.width, avi.height);
        int n = 0;
        for (auto fr : avi.frames) {
            if (!dec.Decode(fr)) continue;
            char name[32];
            std::snprintf(name, sizeof name, "%03d.png", n++);
            WriteFile((fs::path(outDir) / "intro" / name).string(), EncodePng(dec.Width(), dec.Height(), dec.Pixels()));
        }
        std::printf("decoded %d intro frames (%dx%d @ %.2f fps)\n", n, avi.width, avi.height,
                    avi.usPerFrame ? 1e6 / avi.usPerFrame : 0.0);
    }
    return 0;
}
