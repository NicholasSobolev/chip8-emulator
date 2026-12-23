#include "chip8.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <iostream>
#include <string>
#include <exception>

void renderLcdStyle(SDL_Renderer* renderer, SDL_Texture* texture, int width, int height, int scale);

int main(int argc, char** argv) {
    std::string romPath{"../roms/games/Space Invaders [David Winter].ch8"};
    if (argc > 2) {
        std::cerr << "usage: chip8-emulator [rom]\n";
        return 1;
    }
    if (argc == 2) {
        romPath = argv[1];
    }

    const int SCALE{15};

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);

    SDL_Window* window{SDL_CreateWindow("CHIP-8 Emulator", Chip8::WIDTH * SCALE, Chip8::HEIGHT * SCALE, 0)};
    SDL_Renderer* renderer{SDL_CreateRenderer(window, nullptr)};

    {
        Chip8 chip8;
        try {
            chip8.loadRom(romPath);
        } catch (const std::exception& err) {
            std::cerr << "Error: " << err.what() << '\n';
            return 1;
        }

        chip8.initDoubleBuffer(renderer);

        const int TARGET_FPS{60};
        const int CYCLES_PER_FRAME{9};

        // games move sprites by erasing and redrawing them, which makes them blink.
        // fading pixels out over ~4 frames instead of cutting to black hides the gap
        const int FADE_PER_FRAME{64};
        std::array<int, Chip8::WIDTH * Chip8::HEIGHT> brightness{};

        bool isRunning{true};
        SDL_Event event{};

        Uint64 lastFrameTime{SDL_GetPerformanceCounter()};
        Uint64 accumulator{0};

        while (isRunning) {
            Uint64 currentTime{SDL_GetPerformanceCounter()};
            Uint64 deltaMs{(currentTime - lastFrameTime) * 1000 / SDL_GetPerformanceFrequency()};

            accumulator += deltaMs;
            const int FRAME_DURATION_MS{1000 / TARGET_FPS};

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

            if (accumulator >= FRAME_DURATION_MS) {
                int cyclesToExecute{static_cast<int>((accumulator / FRAME_DURATION_MS) * CYCLES_PER_FRAME)};

                for (int i{0}; i < cyclesToExecute; ++i) {
                    chip8.emulateCycle();
                }

                accumulator %= FRAME_DURATION_MS;
                chip8.updateTimers();
                chip8.setFrameComplete(true);

                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);

                // redraw every frame, since pixels keep fading even when the game draws nothing
                uint32_t* pixels{};
                int pitch{};
                SDL_LockTexture(chip8.backBuffer, nullptr, reinterpret_cast<void**>(&pixels), &pitch);
                for (std::size_t i{0}; i < chip8.gfx.size(); ++i) {
                    brightness[i] = chip8.gfx[i] ? 255 : std::max(0, brightness[i] - FADE_PER_FRAME);
                    const uint32_t level{static_cast<uint32_t>(brightness[i])};
                    pixels[i] = 0xFF000000 | (level << 16) | (level << 8) | level;
                }
                SDL_UnlockTexture(chip8.backBuffer);

                std::swap(chip8.frontBuffer, chip8.backBuffer);

                renderLcdStyle(renderer, chip8.frontBuffer, Chip8::WIDTH, Chip8::HEIGHT, SCALE);
                SDL_RenderPresent(renderer);
            } else {
                SDL_Delay(1);
            }

            lastFrameTime = currentTime;
        }

        chip8.destroyDoubleBuffer();
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

void renderLcdStyle(SDL_Renderer* renderer, SDL_Texture* texture, int width, int height, int scale) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

    const int pixelSize{scale};
    const int gap{0};

    for (int y{0}; y < height; ++y) {
        for (int x{0}; x < width; ++x) {
            SDL_FRect srcRect{static_cast<float>(x), static_cast<float>(y), 1.0f, 1.0f};
            SDL_FRect dstRect{
                static_cast<float>(x * pixelSize + gap),
                static_cast<float>(y * pixelSize + gap),
                static_cast<float>(pixelSize - gap),
                static_cast<float>(pixelSize - gap)};
            SDL_RenderTexture(renderer, texture, &srcRect, &dstRect);
        }
    }
}
