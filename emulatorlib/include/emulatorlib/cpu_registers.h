/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#pragma once

#include "emulatorlib/register.h"
#include "utilitylib/integral_suffixes.h"

namespace EmulatorLib
{

enum class MasterInterruptState
{
    DISABLED,
    PENDING,
    ENABLED
};

struct CpuRegisters
{
    CpuRegisters() = default;
    ~CpuRegisters() = default;
    CpuRegisters(const CpuRegisters&) = delete;
    CpuRegisters& operator=(const CpuRegisters&) = delete;
    CpuRegisters(CpuRegisters&&) = delete;
    CpuRegisters& operator=(CpuRegisters&&) noexcept = delete;

    Register8BitRef instructionRegister{backingInstructionRegister};

    Register16BitRef afRegister{backingAfRegister, 0xFFF0_u16};
    Register8BitRef accumulator = afRegister.UpperByteAsRegister();
    Register8BitRef flags = afRegister.LowerByteAsRegister();

    Register16BitRef bcRegister{backingBcRegister};
    Register8BitRef bRegister = bcRegister.UpperByteAsRegister();
    Register8BitRef cRegister = bcRegister.LowerByteAsRegister();

    Register16BitRef deRegister{backingDeRegister};
    Register8BitRef dRegister = deRegister.UpperByteAsRegister();
    Register8BitRef eRegister = deRegister.LowerByteAsRegister();

    Register16BitRef hlRegister{backingHlRegister};
    Register8BitRef hRegister = hlRegister.UpperByteAsRegister();
    Register8BitRef lRegister = hlRegister.LowerByteAsRegister();

    Register16BitRef wzRegister{backingWzRegister};
    Register8BitRef wRegister = wzRegister.UpperByteAsRegister();
    Register8BitRef zRegister = wzRegister.LowerByteAsRegister();

    Register16BitRef programCounter{backingProgramCounterRegister};
    Register16BitRef stackPointer{backingStackPointerRegister};

    MasterInterruptState masterInterruptState = MasterInterruptState::DISABLED;
    bool instructionIsPrefixed = false;

private:
    std::byte backingInstructionRegister{};
    uint16_t backingAfRegister{};
    uint16_t backingBcRegister{};
    uint16_t backingDeRegister{};
    uint16_t backingHlRegister{};
    uint16_t backingWzRegister{};
    uint16_t backingProgramCounterRegister{};
    uint16_t backingStackPointerRegister{};
};

} // namespace EmulatorLib