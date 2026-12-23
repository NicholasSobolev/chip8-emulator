#pragma once

#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_audio.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>

class Chip8 {
public:
    static constexpr uint16_t MEMORY_SIZE{4096};
    static constexpr uint16_t FONT_SIZE{80};
    static constexpr uint16_t PROGRAM_START{0x200};
    static constexpr uint16_t MAX_ROM_SIZE{MEMORY_SIZE - PROGRAM_START};
    static constexpr int WIDTH{64};
    static constexpr int HEIGHT{32};

    Chip8();
    ~Chip8();

    Chip8(const Chip8&) = delete;
    Chip8& operator=(const Chip8&) = delete;

    void loadRom(const std::string& path);
    void emulateCycle();
    void loadFontSet();
    void updateTimers();
    void playBeep();

    // input handling
    void setKeyDown(const int key);
    void setKeyUp(const int key);
    static int getKey(SDL_Scancode scancode);

    // display
    std::array<uint8_t, WIDTH * HEIGHT> gfx{};

    // double buffering
    SDL_Texture* frontBuffer{};
    SDL_Texture* backBuffer{};
    bool frameComplete{false};

    void initDoubleBuffer(SDL_Renderer* renderer);
    void setFrameComplete(bool complete);
    void destroyDoubleBuffer();

private:
    std::array<uint8_t, MEMORY_SIZE> memory{};
    std::array<uint8_t, 16> registers{};
    uint16_t indexRegister{};
    uint16_t programCounter{0x200};
    uint8_t delayTimer{};
    uint8_t soundTimer{};
    uint8_t stackPointer{};
    std::array<uint16_t, 16> stack{};
    std::array<bool, 16> keyStates{};

    uint16_t opcode{};

    // addresses are 12 bits, so anything past 0xFFF wraps back to 0x000
    uint8_t& memoryAt(std::size_t address);

    // font and opcode helpers
    void fetchOpcode();
    void decodeAndExecute();
    void execute0x0(uint16_t opcode);
    void execute0x2(uint16_t nnn);
    void execute0xD(uint8_t x, uint8_t y, uint8_t n);
    void execute0xE(uint8_t x, uint8_t kk);
    void execute0x8(uint8_t x, uint8_t y, uint8_t n);
    void execute0xF(uint8_t x, uint8_t kk);

    // RNG for opcode 0xC
    std::mt19937 rng;
    std::uniform_int_distribution<uint8_t> dist;

    // audio
    SDL_AudioStream* audioStream;
};
