/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#pragma once

#include "emulatorlib/register.h"

namespace EmulatorLib
{

struct PpuRegisters
{
    Register8Bit lcdc{};
    Register8Bit stat{0x00_b, 0x7F_b, UnmaskedBitValue::ONE};
    Register8Bit scrollY{};
    Register8Bit scrollX{};
    Register8Bit scanlineY{};
    Register8Bit scanlineCompare{};
};

} // namespace EmulatorLib