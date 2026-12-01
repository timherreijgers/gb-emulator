/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#include "emulatorlib/address_bus.h"
#include "emulatorlib/cpu.h"
#include "emulatorlib/interrupt/interrupt.h"
#include "emulatorlib/interrupt/interrupt_controller.h"
#include "emulatorlib/test/address_bus_addressable_mock.h"
#include "emulatorlib/test/program_stub.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace EmulatorLib::Test
{

namespace
{

struct InterruptDestinationPair
{
    Interrupt interrupt;
    uint16_t destination;
};

} // namespace

class CpuInterruptHandlingTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_program.WriteProgram({0xD9_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b,
                                0xD9_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b,
                                0xD9_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b,
                                0xD9_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b,
                                0xD9_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b, 0x00_b});
    }

    testing::NiceMock<AddressBusAddressableMock> m_addressableMock;
    ProgramStub m_program{0x40};
    InterruptController m_interruptController;
    AddressBus m_bus{{m_addressableMock, m_program, m_interruptController}};
    Cpu m_cpu{m_bus, m_interruptController};
};

class CpuInterruptHandlingParamTest : public CpuInterruptHandlingTest, public ::testing::WithParamInterface<InterruptDestinationPair>
{
};

TEST_P(CpuInterruptHandlingParamTest, HandlingInterrupt)
{
    [[maybe_unused]] const auto [interrupt, destination] = GetParam();

    // Loading 0x101
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x101));

    // Loading 0x102
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x102));

    // Enable all interrupts
    m_interruptController.WriteToAddress(0xFFFF, 0x1F_b);
    m_interruptController.RequestInterrupt(interrupt);
    m_cpu.Registers().masterInterruptState = MasterInterruptState::ENABLED;
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x103));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x102));
    ASSERT_THAT(m_cpu.Registers().stackPointer, ::testing::Eq(0xFFFE));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x102));
    ASSERT_THAT(m_cpu.Registers().stackPointer, ::testing::Eq(0xFFFD));

    EXPECT_CALL(m_addressableMock, WriteToAddress(0xFFFD, 0x01_b));
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x102));
    ASSERT_THAT(m_cpu.Registers().stackPointer, ::testing::Eq(0xFFFC));
    ASSERT_THAT(m_cpu.Registers().masterInterruptState, ::testing::Eq(MasterInterruptState::ENABLED));

    EXPECT_CALL(m_addressableMock, WriteToAddress(0xFFFC, 0x02_b));
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(destination));
    ASSERT_THAT(m_cpu.Registers().masterInterruptState, ::testing::Eq(MasterInterruptState::DISABLED));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0xD9_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(destination + 1));
}

INSTANTIATE_TEST_SUITE_P(CpuInterruptHandlingTest, CpuInterruptHandlingParamTest,
                         ::testing::Values(
                             InterruptDestinationPair{Interrupt::VBlank, 0x40},
                             InterruptDestinationPair{Interrupt::Lcd, 0x48},
                             InterruptDestinationPair{Interrupt::Timer, 0x50},
                             InterruptDestinationPair{Interrupt::Serial, 0x58},
                             InterruptDestinationPair{Interrupt::Joypad, 0x60}));

TEST_F(CpuInterruptHandlingTest, HighPriorityInterruptComesDuringInterruptHandling_HandlesHigherPriorityInterrupt)
{
    // Loading 0x101
    m_cpu.Step();
    // Loading 0x102
    m_cpu.Step();

    // Enable all interrupts
    m_interruptController.WriteToAddress(0xFFFF, 0x1F_b);
    m_interruptController.RequestInterrupt(Interrupt::Joypad);
    m_cpu.Registers().masterInterruptState = MasterInterruptState::ENABLED;
    m_cpu.Step();
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.RequestInterrupt(Interrupt::VBlank);
    m_cpu.Step();
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x40));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0xD9_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x41));
}

TEST_F(CpuInterruptHandlingTest, VBlankRequestedAfterHighBytePush_HandlesVBlankBeforeJoypad)
{
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.WriteToAddress(0xFFFF, 0x1F_b);
    m_interruptController.RequestInterrupt(Interrupt::Joypad);
    m_cpu.Registers().masterInterruptState = MasterInterruptState::ENABLED;
    m_cpu.Step();
    m_cpu.Step();
    m_cpu.Step();

    EXPECT_CALL(m_addressableMock, WriteToAddress(0xFFFD, 0x01_b));
    m_cpu.Step();
    m_interruptController.RequestInterrupt(Interrupt::VBlank);

    EXPECT_CALL(m_addressableMock, WriteToAddress(0xFFFC, 0x02_b));
    m_cpu.Step();
    EXPECT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x40));
    EXPECT_THAT(m_interruptController.ReadFromAddress(0xFF0F), ::testing::Eq(0xF0_b));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0xD9_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x41));
}

TEST_F(CpuInterruptHandlingTest, InterruptIsCleared_DuringInterruptHandlerExecution_ContinuesExecutionFrom0000)
{
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.WriteToAddress(0xFFFF, 0x1F_b);
    m_interruptController.RequestInterrupt(Interrupt::VBlank);
    m_cpu.Registers().masterInterruptState = MasterInterruptState::ENABLED;
    m_cpu.Step();
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.Acknowledge(Interrupt::VBlank);
    m_cpu.Step();
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x0000));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x0001));
}

TEST_F(CpuInterruptHandlingTest, InterruptIsDisabled_DuringInterruptHandlerExecution_ContinuesExecutionFrom0000)
{
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.WriteToAddress(0xFFFF, 0x1F_b);
    m_interruptController.RequestInterrupt(Interrupt::VBlank);
    m_cpu.Registers().masterInterruptState = MasterInterruptState::ENABLED;
    m_cpu.Step();
    m_cpu.Step();
    m_cpu.Step();

    m_interruptController.WriteToAddress(0xFFFF, 0x00_b);
    m_cpu.Step();
    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x0000));

    m_cpu.Step();
    ASSERT_THAT(m_cpu.Registers().instructionRegister, ::testing::Eq(0x00_b));
    ASSERT_THAT(m_cpu.Registers().programCounter, ::testing::Eq(0x0001));
}


} // namespace EmulatorLib::Test
