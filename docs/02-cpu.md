# CPU Architecture

## CPU Class (`emulatorlib/include/emulatorlib/cpu.h`, `emulatorlib/src/cpu.cpp`)

The CPU is the central execution unit. It owns registers and dispatches opcodes via a lookup table.

### Construction
- Takes references to `AddressBus` and `InterruptAcknowledgeable`
- Initializes a simplified starting state; it does not execute the Nintendo boot ROM and is not a model-accurate hardware power-up sequence:
  - `AF` = `0x0180` (A=0x01, Zero flag set; the lower four flag bits are masked to zero)
  - `BC` = `0x0013`
  - `DE` = `0x00D8`
  - `HL` = `0x014D`
  - `WZ` = `0x0000` (internal register for indirect addressing)
  - `PC` = `0x0100` (start address)
  - `SP` = `0xFFFE`
  - Master interrupt state = `DISABLED`
  - The register values are selected by this implementation; actual post-boot values vary by Game Boy model
  - Interrupt entry and memory-mapped interrupt registers are implemented with limitations described in
    [Interrupt subsystem](08-interrupts.md); sound is not implemented

### Execution Model
The CPU runs on a single public method: `Step()`

```
Step() {
    1. Resume current coroutine (co_yield or co_return)
    2. If coroutine not done → return (multi-cycle instruction)
    3. Promote master-interrupt enable if it was pending before resuming and remains pending
    4. Read next opcode from memory at PC
    5. Increment PC
    6. If continuing a CB prefix, select the extended handler and return
    7. Select the base opcode handler
    8. If master interrupts are enabled and a request is pending, replace that handler
       with the shared interrupt-entry coroutine
}
```

The selected coroutine begins executing on the next `Step()`. The decision to begin interrupt entry happens after
opcode fetch and PC increment; the entry coroutine compensates by decrementing PC. It clears IME and selects
the pending source immediately before the low-byte stack write, then sets the vector and acknowledges that source.
No pending source at that point selects `0x0000` without acknowledgement. See
[Interrupt subsystem](08-interrupts.md) for sequencing and accuracy limitations.

### Opcode Dispatch
- `std::array<OpcodeHandler, 256>` mapping each opcode to its mnemonic and coroutine factory
- Created by `CreateOpcodeHandlers()` in `opcode_handler_map.h`
- Every opcode entry carries its mnemonic; unimplemented opcodes dispatch to `UnimplementedOpcode`, while illegal opcodes dispatch to `IllegalOpcode`
- Illegal opcodes are `0xD3`, `0xDB`, `0xDD`, `0xE3`, `0xE4`, `0xEB`, `0xEC`, `0xED`, `0xF4`, `0xFC`, and `0xFD`
- Both error messages include the current opcode value: `Unimplemented opcode: <value>` or `Illegal opcode: <value>`
- 0x00 (NOP) is the only explicitly trivial handler

### Coroutine-Based Multi-Cycle Execution
- Each instruction is a coroutine (`InstructionHandler`)
- `co_yield std::monostate{}` = advance one emulated M-cycle before the next coroutine resume
- `co_return` = instruction complete, can fetch next opcode
- The coroutine scheduler delays opcode fetching until the current handler completes; this is a simplified timing model, not bus arbitration or a complete hardware bus model
- Exception safety: coroutine stores `std::exception_ptr`, re-thrown in next `Step()`

## CpuRegisters (`emulatorlib/include/emulatorlib/cpu_registers.h`)

All CPU registers. Uses private backing storage and reference-backed `Register<T>` wrappers. `CpuRegisters` is
neither copyable nor movable so its register references remain attached to its own storage.

### Register Pairs (16-bit)
| Register | Backing        | Purpose          |
|----------|---------------|------------------|
| `afRegister` | `backingAfRegister` | A + Flags |
| `bcRegister` | `backingBcRegister` | General purpose |
| `deRegister` | `backingDeRegister` | General purpose |
| `hlRegister` | `backingHlRegister` | Memory addressing |
| `wzRegister` | `backingWzRegister` | Internal scratch pair; not an LR35902-visible register |
| `programCounter` | `backingProgramCounterRegister` | Program counter |
| `stackPointer` | `backingStackPointerRegister` | Stack pointer |

### Register Bytes (8-bit)
- Each 16-bit register exposes `.UpperByteAsRegister()` and `.LowerByteAsRegister()` 
- These return `Register8BitRef` views by value that share the same backing memory
- E.g., `accumulator` references the upper byte of `afRegister`, `flags` references the lower byte

### Special Registers
- `instructionRegister` — internal latch for the current opcode; it is not the hardware `B` register
- IE and IF are owned by `InterruptController`, not `CpuRegisters`.
- `masterInterruptState` — master interrupt-enable state:
  - `DISABLED` — interrupt handling is disabled (the initial state)
  - `PENDING` — `EI` has requested enabling after its required delay
  - `ENABLED` — interrupt handling is enabled

`EI` first sets the state to `PENDING`. `Cpu::Step()` promotes it to `ENABLED` after the complete subsequent instruction,
including all emulated cycles of a multi-cycle handler. For a CB-prefixed instruction, the current scheduler promotes
the state when the prefix handler completes, before the extended handler executes; this remains an accuracy limitation.
`DI` immediately sets the state to `DISABLED`, cancelling a pending `EI` enable.

## CpuFlags (`emulatorlib/include/emulatorlib/cpu_flags.h`, `emulatorlib/src/cpu_flags.cpp`)

Four CPU flags are stored in bits 7, 6, 5, and 4 of `F`. Bits 3-0 are unused and read as zero; `CpuRegisters` masks
them off when writing the `AF` pair:

| Flag        | Bit | Value  | Description                    |
|-------------|-----|--------|--------------------------------|
| Zero (Z)    | 7   | `0x80` | Result was zero                |
| Subtract (N)| 6   | `0x40` | Subtraction flag                |
| Half Carry (H)| 5 | `0x20` | Carry/borrow between bits 3 and 4 for 8-bit arithmetic |
| Carry (C)   | 4   | `0x10` | Carry/borrow out of bit 7 for 8-bit arithmetic |

### Usage Pattern
Flags are combined via `operator|` and set as bytes:
```cpp
cpuRegisters.flags.value = 0x00_b;
cpuRegisters.flags.value |= result == 0x00_b ? CpuFlags::Zero.AsByte() : 0x00_b;
cpuRegisters.flags.value |= (carry & UtilityLib::BitMask<3>) > 0x00_b ? CpuFlags::HalfCarry.AsByte() : 0x00_b;
cpuRegisters.flags.value |= (carry & UtilityLib::BitMask<7>) > 0x00_b ? CpuFlags::Carry.AsByte() : 0x00_b;
```

`CpuFlags` keeps its byte conversion, dereference, and bitwise-OR operations inline and `constexpr`; its four
named flag values remain defined in `cpu_flags.cpp`.

## Register Class (`emulatorlib/include/emulatorlib/register.h`)

A template wrapper `Register<T>` that applies a mask to selected operations:
- `value` — owned storage when `T` is a value type, or a reference to external storage when `T` is a reference
- `RawType` — `T` without cv-qualifiers and references; `Register8Bit`/`Register16Bit` own their values, while
  `Register8BitRef`/`Register16BitRef` refer to external storage
- `mask` — bits retained by masked writes and conversions
- `unmaskedBitValue` — when `UnmaskedBitValue::ONE`, conversion to `RawType` synthesizes ones outside the mask
- Assignment, `+=`, `-=`, `&=`, `|=`, and `^=` apply the mask; `+` and `-` perform arithmetic on the masked current value, then mask the result
- Conversion to `RawType` returns `value & mask` by default; the optional read behavior is described in [Registers](09-registers.md)
- `LowerByteAsRegister()` / `UpperByteAsRegister()` — expose byte sub-register views for 16-bit registers
- Post-increment/decrement and comparisons operate directly on backing values
- `PrintTo(const Register&, std::ostream*)` — Google Test diagnostic printer; formats the backing value as
  `Register{<value>}` without applying the register mask
