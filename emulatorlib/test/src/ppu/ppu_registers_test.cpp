/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#include "emulatorlib/ppu/ppu.h"
#include "emulatorlib/ppu/ppu_registers.h"
#include "instruction_handlers/register_concepts.h"


#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace EmulatorLib::Test
{

namespace
{

struct PpuRegisterTestParam
{
    std::byte defaultValue;
    std::byte mask;
    uint16_t address;
    std::function<Register8Bit&(PpuRegisters&)> registerGetter;
};

} // namespace

class PpuRegisterTest : public ::testing::TestWithParam<PpuRegisterTestParam>
{
protected:
    void SetUp() override
    {
    }

    Ppu m_ppu;
    PpuRegisters& m_registers = m_ppu.Registers();
};

TEST_P(PpuRegisterTest, Reading_ByDefault_ReturnsDefaultValue)
{
    [[maybe_unused]] const auto [defaultValue, mask, address, registerGetter] = GetParam();

    EXPECT_THAT(registerGetter(m_registers), ::testing::Eq(defaultValue));
}

TEST_P(PpuRegisterTest, WritingLCDC_ByAddress_WritesValueToBackingRegister)
{
    [[maybe_unused]] const auto [defaultValue, mask, address, registerGetter] = GetParam();

    m_ppu.WriteToAddress(address, 0xFF_b & mask);
    EXPECT_THAT(registerGetter(m_registers), ::testing::Eq(0xFF_b));
}

TEST_P(PpuRegisterTest, ReadingLCDC_ByAddress_ReturnsValueFromBackingRegister)
{
    [[maybe_unused]] const auto [defaultValue, mask, address, registerGetter] = GetParam();

    registerGetter(m_registers) = 0xFF_b & mask;
    EXPECT_THAT(m_ppu.ReadFromAddress(address), ::testing::Eq(0xFF_b));
}

INSTANTIATE_TEST_SUITE_P(
    PpuRegisterTest, PpuRegisterTest,
    ::testing::Values(
        PpuRegisterTestParam{0x00_b, 0xFF_b, 0xFF40, [](PpuRegisters& regs) -> Register8Bit& { return regs.lcdc; }},
        PpuRegisterTestParam{0x80_b, 0x7F_b, 0xFF41, [](PpuRegisters& regs) -> Register8Bit& { return regs.stat; }},
        PpuRegisterTestParam{0x00_b, 0xFF_b, 0xFF42, [](PpuRegisters& regs) -> Register8Bit& { return regs.scrollY; }},
        PpuRegisterTestParam{0x00_b, 0xFF_b, 0xFF43, [](PpuRegisters& regs) -> Register8Bit& { return regs.scrollX; }},
        PpuRegisterTestParam{0x00_b,
                             0xFF_b,
                             0xFF44,
                             [](PpuRegisters& regs) -> Register8Bit& { return regs.scanlineY; }},
        PpuRegisterTestParam{0x00_b, 0xFF_b, 0xFF45, [](PpuRegisters& regs) -> Register8Bit& {
                                 return regs.scanlineCompare;
                             }}));

} // namespace EmulatorLib::Test
