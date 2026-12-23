#include "chip8.h"

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_audio.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

Chip8::Chip8() : rng{std::random_device{}()}, dist{0, 255}, audioStream{nullptr} {
    loadFontSet();

    // init audio
    SDL_AudioSpec spec{};
    spec.freq = 44100;
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;

    audioStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!audioStream) {
        std::cerr << "Failed to open audio stream: " << SDL_GetError() << std::endl;
    } else {
        SDL_ResumeAudioStreamDevice(audioStream);
    }
}

Chip8::~Chip8() {
    if (audioStream) {
        SDL_DestroyAudioStream(audioStream);
    }
}

void Chip8::loadFontSet() {
    const uint8_t fontSet[FONT_SIZE]{
        0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
        0x20, 0x60, 0x20, 0x20, 0x70, // 1
        0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
        0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
        0x90, 0x90, 0xF0, 0x10, 0x10, // 4
        0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
        0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
        0xF0, 0x10, 0x20, 0x40, 0x40, // 7
        0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
        0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
        0xF0, 0x90, 0xF0, 0x90, 0x90, // A
        0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
        0xF0, 0x80, 0x80, 0x80, 0xF0, // C
        0xE0, 0x90, 0x90, 0x90, 0xE0, // D
        0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
        0xF0, 0x80, 0xF0, 0x80, 0x80  // F
    };

    for (std::size_t i{0}; i < FONT_SIZE; ++i) {
        memory[i] = fontSet[i]; // store in interpreter area (0x000 - 0x1FF)
    }
}

void Chip8::loadRom(const std::string& path) {
    // open with the get pointer at the end so tellg() gives the file size
    std::ifstream rom{path, std::ios::binary | std::ios::ate};
    if (!rom) {
        throw std::runtime_error("Failed to open ROM: " + path);
    }

    const auto size{rom.tellg()};
    if (size < 0 || size > MAX_ROM_SIZE) {
        throw std::runtime_error("ROM file too large or invalid: " + path);
    }

    // move get pointer back to the beginning, then read into memory starting at 0x200
    // (read() expects a char buffer, so cast the uint8_t pointer)
    rom.seekg(0, std::ios::beg);
    rom.read(reinterpret_cast<char*>(&memory[PROGRAM_START]), size);
    if (!rom) {
        throw std::runtime_error("Failed to read ROM file: " + path);
    }
}

void Chip8::emulateCycle() {
    fetchOpcode();
    decodeAndExecute();
}

uint8_t& Chip8::memoryAt(std::size_t address) {
    return memory[address & 0xFFF];
}

void Chip8::fetchOpcode() {
    opcode = static_cast<uint16_t>((memoryAt(programCounter) << 8) | memoryAt(programCounter + 1u));
    programCounter += 2;
}

void Chip8::decodeAndExecute() {
    const uint8_t firstNibble{static_cast<uint8_t>((opcode >> 12) & 0xF)};
    const uint8_t x{static_cast<uint8_t>((opcode >> 8) & 0xF)};
    const uint8_t y{static_cast<uint8_t>((opcode >> 4) & 0xF)};
    const uint8_t n{static_cast<uint8_t>(opcode & 0xF)};
    const uint8_t kk{static_cast<uint8_t>(opcode & 0xFF)};
    const uint16_t nnn{static_cast<uint16_t>(opcode & 0xFFF)};

    switch (firstNibble) {
    case 0x0: {
        execute0x0(opcode);
        break;
    }

    case 0x1: { // jump to location nnn
        programCounter = nnn;
        break;
    }

    case 0x2: { // call subroutine at nnn
        execute0x2(nnn);
        break;
    }

    case 0x3: { // skip next instruction if Vx = kk
        if (registers[x] == kk) {
            programCounter += 2;
        }
        break;
    }

    case 0x4: { // skip next instruction if Vx != kk
        if (registers[x] != kk) {
            programCounter += 2;
        }
        break;
    }

    case 0x5: { // skip next instruction if Vx = Vy
        if (registers[x] == registers[y]) {
            programCounter += 2;
        }
        break;
    }

    case 0x6: {
        registers[x] = kk;
        break;
    }

    case 0x7: {
        registers[x] += kk;
        break;
    }

    case 0x8: {
        execute0x8(x, y, n);
        break;
    }

    case 0x9: {
        if (registers[x] != registers[y]) {
            programCounter += 2;
        }
        break;
    }

    case 0xA: {
        indexRegister = nnn;
        break;
    }

    case 0xB: {
        programCounter = nnn + registers[0];
        break;
    }

    case 0xC: {
        const uint8_t random{dist(rng)};
        registers[x] = random & kk;
        break;
    }

    case 0xD: {
        execute0xD(x, y, n);
        break;
    }

    case 0xE: {
        execute0xE(x, kk);
        break;
    }

    case 0xF: {
        execute0xF(x, kk);
        break;
    }
    }
}

void Chip8::execute0x0(uint16_t opcode) {
    if (opcode == 0x00E0) {
        gfx.fill(0);
    } else if (opcode == 0x00EE) {
        if (stackPointer == 0) {
            throw std::runtime_error("Stack underflow on return");
        }
        programCounter = stack[stackPointer];
        --stackPointer;
    }
}

void Chip8::execute0x2(uint16_t nnn) {
    if (stackPointer >= 15) {
        throw std::runtime_error("Stack overflow on call");
    }
    ++stackPointer;
    stack[stackPointer] = programCounter;
    programCounter = nnn;
}

void Chip8::execute0xD(uint8_t x, uint8_t y, uint8_t n) {
    const uint8_t xPos{static_cast<uint8_t>(registers[x] % WIDTH)};
    const uint8_t yPos{static_cast<uint8_t>(registers[y] % HEIGHT)};
    const uint8_t heightN{n}; // low nibble (how many rows tall the sprite is)

    registers[0xF] = 0; // assume no collision

    // the start position wraps, but pixels past the right or bottom edge are cut off
    for (int row{0}; row < heightN && yPos + row < HEIGHT; ++row) {
        const uint8_t sprite{memoryAt(indexRegister + static_cast<std::size_t>(row))}; // read sprite row from memory starting at indexRegister

        for (int bit{0}; bit < 8 && xPos + bit < WIDTH; ++bit) {
            if (sprite & (0x80 >> bit)) { // check if pixel is set in sprite
                const std::size_t pixelIndex{static_cast<std::size_t>((yPos + row) * WIDTH + xPos + bit)};

                if (gfx[pixelIndex] == 1) {
                    registers[0xF] = 1; // collision found
                }
                gfx[pixelIndex] ^= 1; // xor to display
            }
        }
    }
}

void Chip8::setFrameComplete(bool complete) {
    frameComplete = complete;
}

void Chip8::execute0xE(uint8_t x, uint8_t kk) {
    switch (kk) {
    case 0x9E: {
        if (keyStates[registers[x] & 0xF]) {
            programCounter += 2;
        }
        break;
    }
    case 0xA1: {
        if (!keyStates[registers[x] & 0xF]) {
            programCounter += 2;
        }
        break;
    }
    }
}

void Chip8::execute0x8(uint8_t x, uint8_t y, uint8_t n) {
    switch (n) {
    case 0x0: {
        registers[x] = registers[y];
        break;
    }
    case 0x1: {
        registers[x] |= registers[y];
        break;
    }
    case 0x2: {
        registers[x] &= registers[y];
        break;
    }
    case 0x3: {
        registers[x] ^= registers[y];
        break;
    }
    case 0x4: {
        const uint16_t sum{static_cast<uint16_t>(registers[x] + registers[y])};
        registers[x] = static_cast<uint8_t>(sum);
        registers[0xF] = (sum > 0xFF) ? 1 : 0;
        break;
    }
    case 0x5: {
        const uint8_t flag{registers[x] >= registers[y]};
        registers[x] -= registers[y];
        registers[0xF] = flag;
        break;
    }
    case 0x6: {
        const uint8_t flag{static_cast<uint8_t>(registers[x] & 0x1)};
        registers[x] >>= 1;
        registers[0xF] = flag;
        break;
    }
    case 0x7: {
        const uint8_t flag{registers[y] >= registers[x]};
        registers[x] = registers[y] - registers[x];
        registers[0xF] = flag;
        break;
    }
    case 0xE: {
        const uint8_t flag{(registers[x] & 0x80) != 0};
        registers[x] <<= 1;
        registers[0xF] = flag;
        break;
    }
    default: {
        throw std::runtime_error(std::format("Unknown 0x8 opcode: 0x{:04X}", opcode));
    }
    }
}

void Chip8::execute0xF(uint8_t x, uint8_t kk) {
    switch (kk) {
    case 0x07: {
        registers[x] = delayTimer;
        break;
    }
    case 0x0A: {
        bool keyPressed{false};
        for (std::size_t i{0}; i < keyStates.size(); ++i) {
            if (keyStates[i]) {
                registers[x] = static_cast<uint8_t>(i);
                keyPressed = true;
                break;
            }
        }
        if (!keyPressed) {
            programCounter -= 2; // wait for key press
        }
        break;
    }
    case 0x15: {
        delayTimer = registers[x];
        break;
    }
    case 0x18: {
        soundTimer = registers[x];
        break;
    }
    case 0x1E: {
        indexRegister = (indexRegister + registers[x]) & 0xFFF;
        break;
    }
    case 0x29: {
        indexRegister = registers[x] * 5;
        break;
    }
    case 0x33: {
        const uint8_t value{registers[x]};
        memoryAt(indexRegister) = value / 100;
        memoryAt(indexRegister + 1u) = (value / 10) % 10;
        memoryAt(indexRegister + 2u) = value % 10;
        break;
    }
    case 0x55: {
        for (std::size_t i{0}; i <= static_cast<std::size_t>(x); ++i) {
            memoryAt(indexRegister + i) = registers[i];
        }
        break;
    }
    case 0x65: {
        for (std::size_t i{0}; i <= static_cast<std::size_t>(x); ++i) {
            registers[i] = memoryAt(indexRegister + i);
        }
        break;
    }
    default: {
        throw std::runtime_error(std::format("Unknown 0xF opcode: 0x{:04X}", opcode));
    }
    }
}

void Chip8::playBeep() {
    if (!audioStream) {
        return;
    }

    const int sampleRate{44100};
    const int beepFrequency{800};
    const std::size_t numSamples{sampleRate / 60}; // ~735 samples per frame at 60Hz

    std::vector<int16_t> beepSamples(numSamples); // parentheses: size, not a list of values

    for (std::size_t i{0}; i < numSamples; ++i) {
        // make square wave
        beepSamples[i] = ((i % (sampleRate / beepFrequency)) < (sampleRate / (beepFrequency * 2)))
                             ? 8000
                             : -8000;
    }

    SDL_PutAudioStreamData(audioStream, beepSamples.data(), static_cast<int>(beepSamples.size() * sizeof(int16_t)));
}

void Chip8::updateTimers() {
    if (delayTimer > 0) {
        --delayTimer;
    }

    if (soundTimer > 0) {
        playBeep();
        --soundTimer;
    }
}

void Chip8::setKeyDown(const int key) {
    if (key >= 0 && key < 16) {
        keyStates[static_cast<std::size_t>(key)] = true;
    }
}

void Chip8::setKeyUp(const int key) {
    if (key >= 0 && key < 16) {
        keyStates[static_cast<std::size_t>(key)] = false;
    }
}

void Chip8::initDoubleBuffer(SDL_Renderer* renderer) {
    frontBuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT);
    if (!frontBuffer) {
        throw std::runtime_error("Failed to create front texture");
    }

    backBuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, WIDTH, HEIGHT);
    if (!backBuffer) {
        SDL_DestroyTexture(frontBuffer);
        throw std::runtime_error("Failed to create back texture");
    }

    uint32_t* pixels{};
    int pitch{};
    SDL_LockTexture(backBuffer, nullptr, reinterpret_cast<void**>(&pixels), &pitch);
    std::fill(pixels, pixels + WIDTH * HEIGHT, 0xFF000000);
    SDL_UnlockTexture(backBuffer);
}

void Chip8::destroyDoubleBuffer() {
    if (backBuffer) {
        SDL_DestroyTexture(backBuffer);
    }
    if (frontBuffer) {
        SDL_DestroyTexture(frontBuffer);
    }
    frontBuffer = backBuffer = nullptr;
}

int Chip8::getKey(SDL_Scancode scancode) {
    struct KeyMapping {
        SDL_Scancode scancode;
        int chip8Key;
    };

    static constexpr KeyMapping keyMappings[]{
        {SDL_SCANCODE_1, 0x1}, // row 1
        {SDL_SCANCODE_2, 0x2},
        {SDL_SCANCODE_3, 0x3},
        {SDL_SCANCODE_4, 0xC},
        {SDL_SCANCODE_Q, 0x4}, // row 2
        {SDL_SCANCODE_W, 0x5},
        {SDL_SCANCODE_E, 0x6},
        {SDL_SCANCODE_R, 0xD},
        {SDL_SCANCODE_A, 0x7}, // row 3
        {SDL_SCANCODE_S, 0x8},
        {SDL_SCANCODE_D, 0x9},
        {SDL_SCANCODE_F, 0xE},
        {SDL_SCANCODE_Z, 0xA}, // row 4
        {SDL_SCANCODE_X, 0x0},
        {SDL_SCANCODE_C, 0xB},
        {SDL_SCANCODE_V, 0xF},
    };

    for (const auto& mapping : keyMappings) {
        if (mapping.scancode == scancode) {
            return mapping.chip8Key;
        }
    }

    return -1;
}
