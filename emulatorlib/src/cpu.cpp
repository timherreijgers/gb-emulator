/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#include "emulatorlib/cpu.h"

#include "emulatorlib/cpu_flags.h"
#include "utilitylib/byte_utils.h"

#include "extended_instruction_handlers/extended_opcode_handler_map.h"
#include "instruction_handlers/opcode_handler_map.h"
#include "interrupt/interrupt_handler.h"

namespace EmulatorLib
{

namespace
{

// [[nodiscard]] constexpr auto GetInterruptHandler(Interrupt interrupt) noexcept -> OpcodeHandler
// {
//     switch (interrupt)
//     {
//     case Interrupt::VBlank: return OpcodeHandler{"ISR_VBlank", VBlankInterruptHandler};
//     case Interrupt::Lcd: return OpcodeHandler{"ISR_LCD", LcdInterruptHandler};
//     case Interrupt::Timer: return OpcodeHandler{"ISR_TIMER", TimerInterruptHandler};
//     case Interrupt::Serial: return OpcodeHandler{"ISR_Serial", SerialInterruptHandler};
//     case Interrupt::Joypad: return OpcodeHandler{"ISR_Joypad", JoypadInterruptHandler};
//     }
//     return OpcodeHandler{"ISR_Uknown", UnimplementedOpcode};
// }

} // namespace

Cpu::Cpu(AddressBus& bus, InterruptAcknowledgeable& interruptAcknowledgeable)
    : m_bus(bus)
    , m_interruptAcknowledgeable(interruptAcknowledgeable)
    , m_opcodeHandlers(CreateOpcodeHandlers())
    , m_extendedOpcodeHandlers(CreateExtendedOpcodeHandlers())
    , m_handler(m_opcodeHandlers[0x00].handler(bus, m_registers))
{
    m_registers.instructionRegister = 0x00_b;
    m_registers.accumulator = 0x01_b;
    // TODO: Ensure that the flags are set correctly:
    // https://github.com/gbdev/pandocs/blob/master/src/Power_Up_Sequence.md#cpu-registers
    m_registers.flags = CpuFlags::Zero.AsByte();

    m_registers.programCounter = 0x0100;
    m_registers.stackPointer = 0xFFFE;

    m_registers.bcRegister = 0x0013;
    m_registers.deRegister = 0x00D8;
    m_registers.hlRegister = 0x014D;
    m_registers.wzRegister = 0x0000;
}

void Cpu::Step()
{
    if (m_handler.HasException())
    {
        std::rethrow_exception(m_handler.Exception());
    }

    const auto interruptEnableWasPending = m_registers.masterInterruptState == MasterInterruptState::PENDING;
    m_handler.m_handle.resume();

    if (!m_handler.m_handle.done())
    {
        return;
    }

    if (interruptEnableWasPending && m_registers.masterInterruptState == MasterInterruptState::PENDING)
    {
        m_registers.masterInterruptState = MasterInterruptState::ENABLED;
    }

    const auto instruction = m_bus.ReadFromAddress(m_registers.programCounter);
    m_registers.instructionRegister = instruction;
    m_registers.programCounter++;

    if (m_registers.instructionIsPrefixed)
    {
        m_handler = m_extendedOpcodeHandlers[static_cast<uint8_t>(m_registers.instructionRegister.value)].handler(m_bus, m_registers);
        m_registers.instructionIsPrefixed = false;
        return;
    }

    m_handler = m_opcodeHandlers[static_cast<uint8_t>(m_registers.instructionRegister.value)].handler(m_bus, m_registers);

    if (m_registers.masterInterruptState == MasterInterruptState::ENABLED)
    {
        const auto pending = m_interruptAcknowledgeable.HighestPriorityPending();
        if (!pending)
        {
            return;
        }

        const auto interruptHandler = [&](AddressBus& addressBus, CpuRegisters& cpuRegisters) noexcept -> InstructionHandler {
            return InterruptHandler(m_interruptAcknowledgeable, addressBus, cpuRegisters);
        };

        // const auto interruptHandler = GetInterruptHandler(*pending);
        m_handler = interruptHandler(m_bus, m_registers);
    }
}

auto Cpu::Registers() noexcept -> CpuRegisters&
{
    return m_registers;
}

auto Cpu::Registers() const noexcept -> const CpuRegisters&
{
    return m_registers;
}

} // namespace EmulatorLib