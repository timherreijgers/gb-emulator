# PPU

`Ppu` (`emulatorlib/include/emulatorlib/ppu/ppu.h`, `emulatorlib/src/ppu/ppu.cpp`) is a minimal
`AddressBusAddressable` implementation for a subset of the Game Boy LCD register map. It owns a `PpuRegisters` object
(`emulatorlib/include/emulatorlib/ppu/ppu_registers.h`), exposes it through `Registers()`, and maps the following
addresses to its byte registers:

| Register | Address | `PpuRegisters` member | Mask | Initial read |
|----------|---------|-----------------------|------|--------------|
| LCDC | `0xFF40` | `lcdc` | `0xFF` | `0x00` |
| STAT | `0xFF41` | `stat` | `0x7F` | `0x80` |
| SCY | `0xFF42` | `scrollY` | `0xFF` | `0x00` |
| SCX | `0xFF43` | `scrollX` | `0xFF` | `0x00` |
| LY | `0xFF44` | `scanlineY` | `0xFF` | `0x00` |
| LYC | `0xFF45` | `scanlineCompare` | `0xFF` | `0x00` |

`STAT` starts with a zero backing value and uses `UnmaskedBitValue::ONE`, so bit 7 is synthesized as one on conversion and
readback; writes retain only bits 0–6. Writes to all six mapped addresses currently update their backing register,
including `LY` (`0xFF44`), although the hardware LY register is read-only. Unmapped reads return `0x00` and unmapped
writes are ignored.

The PPU is not instantiated or connected to the address bus in `main.cpp`; CPU execution therefore cannot access these
registers through the application's bus. This implementation provides register storage only: it does not implement
scanline timing or updates, STAT mode behavior, interrupts, VRAM/OAM access, or pixel rendering. The current mapped
register tests are in `emulatorlib/test/src/ppu/ppu_registers_test.cpp`.