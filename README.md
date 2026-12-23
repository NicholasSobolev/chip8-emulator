# chip8-emulator

A CHIP-8 emulator written in C++20 with SDL3.

| Space Invaders | Tetris |
| --- | --- |
| ![Space Invaders gameplay](docs/invaders.gif) | ![Tetris gameplay](docs/tetris.gif) |
| **Brix** | **UFO** |
| ![Brix gameplay](docs/brix.gif) | ![UFO gameplay](docs/ufo.gif) |

## Clone

SDL and the ROMs are git submodules, so clone with `--recurse-submodules`:

```shell
git clone --recurse-submodules https://github.com/NicholasSobolev/chip8-emulator.git
cd chip8-emulator
```

Already cloned without it? Run this from the project folder:

```shell
git submodule update --init --recursive
```

## Build

You need CMake 3.16+ and a C++20 compiler with `std::format` (GCC 13+ or Clang 17+).

```shell
cmake -S . -B build
cmake --build build
```

## Run

Run from the `build` folder, because the default ROM path is relative to it:

```shell
cd build
./chip8-emulator
```

This starts Space Invaders. To play something else, pass a ROM path:

```shell
./chip8-emulator "../roms/games/Tetris [Fran Dachille, 1991].ch8"
```

Keep the quotes, since the filenames contain spaces and brackets.

## Controls

The CHIP-8 keypad is mapped to the left side of the keyboard:

```text
CHIP-8 keypad      Keyboard
1 2 3 C            1 2 3 4
4 5 6 D            Q W E R
7 8 9 E            A S D F
A 0 B F            Z X C V
```

In Space Invaders, press `W` to start and shoot, and `Q` / `E` to move.
Many games have a `.txt` file next to the ROM with instructions.

## Credits

ROMs come from [kripod/chip8-roms](https://github.com/kripod/chip8-roms), a
copy of the Chip-8 Program Pack by Revival Studios. Each game belongs to its
original author.
