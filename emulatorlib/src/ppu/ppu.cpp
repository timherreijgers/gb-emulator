/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#include "emulatorlib/ppu/ppu.h"

#include <ranges>

namespace EmulatorLib
{

namespace
{

constexpr auto g_lcdcAddress = 0xFF40;
constexpr auto g_statAddress = 0xFF41;
constexpr auto g_scrollYAddress = 0xFF42;
constexpr auto g_scrollXAddress = 0xFF43;
constexpr auto g_scanlineYAddress = 0xFF44;
constexpr auto g_scanlineCompareAddress = 0xFF45;

[[nodiscard]] auto CreateRegisterMap(PpuRegisters& registers) -> std::map<uint16_t, Register8Bit&>
{
    return {
        {g_lcdcAddress, registers.lcdc},
        {g_statAddress, registers.stat},
        {g_scrollYAddress, registers.scrollY},
        {g_scrollXAddress, registers.scrollX},
        {g_scanlineYAddress, registers.scanlineY},
        {g_scanlineCompareAddress, registers.scanlineCompare},
    };
}

} // namespace

Ppu::Ppu()
    : m_registerMap(CreateRegisterMap(m_registers))
{
}

[[nodiscard]] auto Ppu::Registers() noexcept -> PpuRegisters&
{
    return m_registers;
}

auto Ppu::Registers() const noexcept -> const PpuRegisters&
{
    return m_registers;
}

void Ppu::WriteToAddress(uint16_t address, std::byte data) noexcept
{
    if (!m_registerMap.contains(address))
    {
        return;
    }

    m_registerMap.at(address) = data;
}

auto Ppu::ReadFromAddress(uint16_t address) const noexcept -> std::byte
{
    if (!m_registerMap.contains(address))
    {
        return 0x00_b;
    }

    return m_registerMap.at(address);
}


} // namespace EmulatorLib