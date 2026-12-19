/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#pragma once

#include "emulatorlib/address_bus.h"
#include "emulatorlib/cpu_registers.h"
#include "emulatorlib/instruction_handler.h"
#include "emulatorlib/interrupt/interrupt_controller.h"

namespace EmulatorLib
{

[[nodiscard]] auto GetInterruptAddress(std::optional<Interrupt> interrupt) noexcept -> uint16_t;

inline auto InterruptHandler(InterruptAcknowledgeable& interruptController, AddressBus& addressBus,
                             CpuRegisters& cpuRegisters) noexcept -> InstructionHandler
{
    cpuRegisters.programCounter--;
    co_yield std::monostate{};

    cpuRegisters.stackPointer--;
    co_yield std::monostate{};

    addressBus.WriteToAddress(cpuRegisters.stackPointer,
                              static_cast<std::byte>(cpuRegisters.programCounter.value >> 8));
    cpuRegisters.stackPointer--;
    co_yield std::monostate{};

    cpuRegisters.masterInterruptState = MasterInterruptState::DISABLED;
    const auto pending = interruptController.HighestPriorityPending();
    addressBus.WriteToAddress(cpuRegisters.stackPointer, static_cast<std::byte>(cpuRegisters.programCounter.value));
    cpuRegisters.programCounter = GetInterruptAddress(pending);

    if (pending)
    {
        interruptController.Acknowledge(*pending);
    }
    co_yield std::monostate{};

    co_return;
}

} // namespace EmulatorLib
