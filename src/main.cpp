// Cosmic (2000, Cube / Playcard) - portable SDL3 reimplementation.
#include "core/Engine.h"

#include <SDL3/SDL_main.h>

int main(int argc, char* argv[]) {
    cosmic::Engine engine;
    return engine.Run(argc, argv);
}
