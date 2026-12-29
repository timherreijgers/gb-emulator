/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#pragma once

#include "emulatorlib/address_bus_addressable.h"
#include "emulatorlib/ppu/ppu_registers.h"

#include <map>

namespace EmulatorLib
{

class Ppu : public AddressBusAddressable
{
public:
    explicit Ppu();

    [[nodiscard]] auto Registers() noexcept -> PpuRegisters&;
    [[nodiscard]] auto Registers() const noexcept -> const PpuRegisters&;

    void WriteToAddress(uint16_t address, std::byte data) noexcept override;
    [[nodiscard]] auto ReadFromAddress(uint16_t address) const noexcept -> std::byte override;

private:
    PpuRegisters m_registers{};
    std::map<uint16_t, Register8Bit&> m_registerMap;
};

} // namespace EmulatorLib