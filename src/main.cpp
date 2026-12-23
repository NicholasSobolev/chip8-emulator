#include "chip8.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

// shuts SDL down when it goes out of scope, so declare it before anything that uses SDL
struct SdlSession {
    SdlSession() {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            throw std::runtime_error(std::string{"Failed to initialize SDL: "} + SDL_GetError());
        }
        // games are playable without sound, so this is only a warning
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            std::cerr << "Failed to initialize audio: " << SDL_GetError() << '\n';
        }
    }
    ~SdlSession() { SDL_Quit(); }

    SdlSession(const SdlSession&) = delete;
    SdlSession& operator=(const SdlSession&) = delete;
};

struct SdlDeleter {
    void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
    void operator()(SDL_Renderer* renderer) const { SDL_DestroyRenderer(renderer); }
    void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
};

template <typename T>
using SdlPtr = std::unique_ptr<T, SdlDeleter>;

template <typename T>
SdlPtr<T> checkSdl(T* resource, const std::string& name) {
    if (!resource) {
        throw std::runtime_error("Failed to create " + name + ": " + SDL_GetError());
    }
    return SdlPtr<T>{resource};
}

void run(const std::string& romPath) {
    const int SCALE{15};

    // destroyed in reverse order: chip8, texture, renderer, window, then SDL itself
    const SdlSession session{};
    const SdlPtr<SDL_Window> window{checkSdl(SDL_CreateWindow("CHIP-8 Emulator", Chip8::WIDTH * SCALE, Chip8::HEIGHT * SCALE, 0), "window")};
    const SdlPtr<SDL_Renderer> renderer{checkSdl(SDL_CreateRenderer(window.get(), nullptr), "renderer")};
    const SdlPtr<SDL_Texture> texture{checkSdl(SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, Chip8::WIDTH, Chip8::HEIGHT), "texture")};
    SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_NEAREST);

    Chip8 chip8;
    chip8.loadRom(romPath);

    // kept in nanoseconds, because rounding to whole milliseconds loses time on every loop
    const Uint64 TARGET_FPS{60};
    const Uint64 FRAME_DURATION_NS{SDL_NS_PER_SECOND / TARGET_FPS};
    const int CYCLES_PER_FRAME{9};

    // games move sprites by erasing and redrawing them, which makes them blink.
    // fading pixels out over ~4 frames instead of cutting to black hides the gap
    const int FADE_PER_FRAME{64};
    std::array<int, Chip8::WIDTH * Chip8::HEIGHT> brightness{};
    std::array<uint32_t, Chip8::WIDTH * Chip8::HEIGHT> pixels{};

    bool isRunning{true};
    SDL_Event event{};

    Uint64 lastFrameTime{SDL_GetTicksNS()};
    Uint64 accumulator{0};

    while (isRunning) {
        const Uint64 currentTime{SDL_GetTicksNS()};
        accumulator += currentTime - lastFrameTime;
        lastFrameTime = currentTime;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                isRunning = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN) {
                int key{chip8.getKey(event.key.scancode)};
                if (key != -1) {
                    chip8.setKeyDown(key);
                }
            } else if (event.type == SDL_EVENT_KEY_UP) {
                int key{chip8.getKey(event.key.scancode)};
                if (key != -1) {
                    chip8.setKeyUp(key);
                }
            }
        }

        if (accumulator >= FRAME_DURATION_NS) {
            // after a stall, catch up one whole frame at a time so the timers keep pace with the CPU
            while (accumulator >= FRAME_DURATION_NS) {
                for (int i{0}; i < CYCLES_PER_FRAME; ++i) {
                    chip8.emulateCycle();
                }
                chip8.updateTimers();
                accumulator -= FRAME_DURATION_NS;
            }

            // redraw every frame, since pixels keep fading even when the game draws nothing
            for (std::size_t i{0}; i < chip8.gfx.size(); ++i) {
                brightness[i] = chip8.gfx[i] ? 255 : std::max(0, brightness[i] - FADE_PER_FRAME);
                const uint32_t level{static_cast<uint32_t>(brightness[i])};
                pixels[i] = 0xFF000000 | (level << 16) | (level << 8) | level;
            }
            if (!SDL_UpdateTexture(texture.get(), nullptr, pixels.data(), Chip8::WIDTH * static_cast<int>(sizeof(uint32_t)))) {
                throw std::runtime_error(std::string{"Failed to update texture: "} + SDL_GetError());
            }

            // one draw call: SDL scales the whole 64x32 texture up
            const SDL_FRect screen{0.0f, 0.0f, static_cast<float>(Chip8::WIDTH * SCALE), static_cast<float>(Chip8::HEIGHT * SCALE)};
            SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255);
            SDL_RenderClear(renderer.get());
            SDL_RenderTexture(renderer.get(), texture.get(), nullptr, &screen);
            SDL_RenderPresent(renderer.get());
        } else {
            SDL_Delay(1);
        }
    }
}

int main(int argc, char** argv) {
    std::string romPath{"../roms/games/Space Invaders [David Winter].ch8"};
    if (argc > 2) {
        std::cerr << "usage: chip8-emulator [rom]\n";
        return 1;
    }
    if (argc == 2) {
        romPath = argv[1];
    }

    try {
        run(romPath);
    } catch (const std::exception& err) {
        std::cerr << "Error: " << err.what() << '\n';
        return 1;
    }
    return 0;
}
