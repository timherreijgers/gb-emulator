/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#include "interrupt/interrupt_handler.h"

namespace EmulatorLib
{

auto GetInterruptAddress(std::optional<Interrupt> interrupt) noexcept -> uint16_t
{
    if (!interrupt)
    {
        return 0x00_u16;
    }

    switch (*interrupt)
    {
    case Interrupt::VBlank:
        return 0x40_u16;
    case Interrupt::Lcd:
        return 0x48_u16;
    case Interrupt::Timer:
        return 0x50_u16;
    case Interrupt::Serial:
        return 0x58_u16;
    case Interrupt::Joypad:
        return 0x60_u16;
    }

    return 0x00_u16;
}

} // namespace EmulatorLib