# Instruction Set Architecture

## Instruction Handler Pattern

All instructions are implemented as C++26 coroutines with signature:

```cpp
auto Execute<Name>(AddressBus& addressBus, CpuRegisters& cpuRegisters) -> InstructionHandler
```

### Multi-Cycle Timing

- `co_yield std::monostate{}` — yield control, indicating the bus is busy (1 M-cycle)
- `co_return` — instruction complete
- The `co_yield` between bus operations prevents reading the next instruction while the bus is active

### Bus Operations

- `addressBus.ReadFromAddress(address)` — read a byte from memory
- `addressBus.WriteToAddress(address, data)` — write a byte to memory
- `cpuRegisters.programCounter++` — increment PC for fetching operands
- `cpuRegisters.zRegister` / `cpuRegisters.wRegister` — temporary storage (used as scratch registers)

## Register Helpers (`instruction_handlers/register_io_helpers.h`)

Lambda-based register accessors used with the template pattern:

```cpp
using RegisterA = decltype([](CpuRegisters& registers) -> Register8BitRef& { return registers.accumulator; });
using RegisterBC = decltype([](CpuRegisters& registers) -> Register16BitRef& { return registers.bcRegister; });
```

All available: `RegisterA`, `RegisterB`, `RegisterC`, `RegisterD`, `RegisterE`, `RegisterH`, `RegisterL`,
`RegisterZ`, `RegisterAF`, `RegisterBC`, `RegisterDE`, `RegisterHL`, `RegisterSP`

### 16-bit Modifiers

```cpp
using Register16BitIncrement = decltype([](Register16BitRef& reg) { reg.value++; });
using Register16BitDecrement = decltype([](Register16BitRef& reg) { reg.value--; });
using RegisterNoModifier = decltype([](Register16BitRef& /*reg*/) {});
```

## Register Concepts (`instruction_handlers/register_concepts.h`)

```cpp
template <typename T> concept ReturnsRegister8Bit  // T(registers) -> Register8BitRef&
template <typename T> concept ReturnsRegister16Bit // T(registers) -> Register16BitRef&
template <typename T> concept RegisterModifier8Bit // t(reg) -> void
template <typename T> concept RegisterModifier16Bit // t(reg) -> void
template <typename T> concept RegisterModifier      // either 8-bit or 16-bit modifier
```

## Flag Helpers (`instruction_handlers/flag_helpers.h`)

Lambda-based flag manipulation functions:

- `CarryIn(registers)` — reads the current Carry flag for instructions that consume it
- `ApplyAdditionFlags(registers, result, carryPerBit)` — rebuilds Zero, HalfCarry, and Carry after 8-bit addition,
  clearing the Subtract flag
- `ApplySubtractionFlags(registers, result, carryPerBit)` — sets Subtract flag and rebuilds Zero, HalfCarry, and Carry
- `ApplyAndFlags(registers, result, carryPerBit)` — rebuilds flags after 8-bit AND, setting HalfCarry, setting Zero
  when the result is zero, and clearing Subtract and Carry
- `ApplyOrFlags(registers, result, carryPerBit)` — rebuilds flags after 8-bit OR, setting Zero when the result is
  zero and clearing Subtract, HalfCarry, and Carry
- `ApplyXorFlags(registers, result, carryPerBit)` — rebuilds flags after 8-bit XOR, setting Zero when the result is
  zero and clearing Subtract, HalfCarry, and Carry

`LD HL, SP+e8` only shares `CarryIn`; it clears Zero and derives its flags according to its distinct instruction
rules.

Each handler header directly includes every public emulator header needed by symbols it uses; it must not depend on an
incidental include order.

## Generic Math Operand Template (`instruction_handlers/mathetical_r.h`)

A generic template pattern for register-to-register arithmetic instructions:

```cpp
template <ReturnsRegister8Bit TargetRegister, MathOperand Operand, SetFlagFunction FlagFunction>
constexpr auto ExecuteMathOperandR = [](const AddressBus& /*addressBus*/, CpuRegisters& cpuRegisters) noexcept -> InstructionHandler
```

Uses concepts to support two operand styles:

- `MathOperandWithoutRegisters<T>` — callable as `T{}(left, right)` returning `MathematicalResult<T>`
- `MathOperandWithRegisters<T>` — callable as `T{}(registers, left, right)` returning `MathematicalResult<T>`
- `SetFlagFunction<T>` — callable as `T{}(registers, result, carry)` returning `void`

### Instantiated Handlers

| Operation | Flags Function          | Handlers                                                                                                                             |
|-----------|-------------------------|--------------------------------------------------------------------------------------------------------------------------------------|
| `ADD`     | `ApplyAdditionFlags`    | `ExecuteAddA`, `ExecuteAddB`, `ExecuteAddC`, `ExecuteAddD`, `ExecuteAddE`, `ExecuteAddH`, `ExecuteAddL`                              |
| `SUB`     | `ApplySubtractionFlags` | `ExecuteSubA`, `ExecuteSubB`, `ExecuteSubC`, `ExecuteSubD`, `ExecuteSubE`, `ExecuteSubH`, `ExecuteSubL`, `ExecuteSubAFromIndirectHL` |
| `CP`      | `ApplySubtractionFlags` | `ExecuteCpA`, `ExecuteCpB`, `ExecuteCpC`, `ExecuteCpD`, `ExecuteCpE`, `ExecuteCpH`, `ExecuteCpL`                                     |
| `ADC`     | `ApplyAdditionFlags`    | `ExecuteAdcA`, `ExecuteAdcB`, `ExecuteAdcC`, `ExecuteAdcD`, `ExecuteAdcE`, `ExecuteAdcH`, `ExecuteAdcL`                              |
| `OR`      | `ApplyOrFlags`          | `ExecuteOrA`, `ExecuteOrB`, `ExecuteOrC`, `ExecuteOrD`, `ExecuteOrE`, `ExecuteOrH`, `ExecuteOrL`                                     |
| `XOR`     | `ApplyXorFlags`         | `ExecuteXorA`, `ExecuteXorB`, `ExecuteXorC`, `ExecuteXorD`, `ExecuteXorE`, `ExecuteXorH`, `ExecuteXorL`                              |

The ADC handlers use `AdcWithCarryWrapper` which extracts the carry flag via `CarryIn()` before calling
`UtilityLib::AddWithCarryIn()`.

## Implemented Instructions

### Load/Move Instructions

| Opcode(s)                                | Mnemonic        | Handler                                            | Description                                |
|------------------------------------------|-----------------|----------------------------------------------------|--------------------------------------------|
| 0x00                                     | NOP             | `ExecuteNoop`                                      | No operation                               |
| 0x01, 0x11, 0x21, 0x31                   | `LD rr, nn`     | `ExecuteLoad*Rn16`                                 | Load 16-bit register with 16-bit immediate |
| 0x06-0x0E, 0x16-0x1E, 0x26-0x2E, 0x3E    | `LD r, n`       | `ExecuteLoad*rn8`                                  | Load 8-bit register with 8-bit immediate   |
| 0x40-0x7F (subset)                       | `LD r, r'`      | `ExecuteLoadRegReg`                                | Register-to-register transfer              |
| 0x70-0x75, 0x77                          | `LD (HL), r`    | `ExecuteLoadIndirectFrom`                          | Store register at HL address               |
| 0x46, 0x4E, 0x56, 0x5E, 0x66, 0x6E, 0x7E | `LD r, (HL)`    | `ExecuteLoadRIndirectRr`                           | Load from HL address into register         |
| 0x02, 0x12                               | `LD (BC/DE), A` | `ExecuteLoadIndirectFrom`                          | Store A at BC/DE address                   |
| 0x0A, 0x1A                               | `LD A, (BC/DE)` | `ExecuteLoadRIndirectRr`                           | Load from BC/DE into A                     |
| 0x22, 0x32                               | `LD (HL+/-), A` | `ExecuteLoadIndirectFrom` with increment/decrement | Store A, adjust HL                         |
| 0x2A, 0x3A                               | `LD A, (HL+/-)` | `ExecuteLoadRIndirectRr` with modifier             | Load from adjusted HL into A               |
| 0x08                                     | `LD (nn), SP`   | `ExecuteLoadA16SP`                                 | Store SP at 16-bit address                 |
| 0xE0                                     | `LD (a), A`     | `ExecuteLoadIndirectA8FromA`                       | Store A at 0xFF00 + a                      |
| 0xE2                                     | `LD (C), A`     | `ExecuteLoadIndirectCFromA`                        | Store A at 0xFF00 + C                      |
| 0xEA                                     | `LD (aaaa), A`  | `ExecuteLoadIndirectA16FromA`                      | Store A at 16-bit address                  |
| 0xF0                                     | `LD A, (a)`     | `ExecuteLoadAFromIndirectA8`                       | Load A from 0xFF00 + a                     |
| 0xF2                                     | `LD A, (C)`     | `ExecuteLoadAFromIndirectC`                        | Load A from 0xFF00 + C                     |
| 0xFA                                     | `LD A, (aaaa)`  | `ExecuteLoadAFromIndirectA16`                      | Load A from 16-bit address                 |
| 0xF8                                     | `LD HL, SP+e`   | `ExecuteLoadSPFromHlPlusE8`                        | HL = SP + sign-extended e8                 |
| 0xF9                                     | `LD SP, HL`     | `ExecuteLoadReg16Reg16`                            | SP = HL                                    |

### Push/Pop Instructions

| Opcode                 | Mnemonic  | Handler         | Description                     |
|------------------------|-----------|-----------------|---------------------------------|
| 0xC1, 0xD1, 0xE1, 0xF1 | `POP rr`  | `ExecutePopRr`  | Pop 16-bit register from stack  |
| 0xC5, 0xD5, 0xE5, 0xF5 | `PUSH rr` | `ExecutePushRr` | Push 16-bit register onto stack |

### Jump Instructions

| Opcode | Mnemonic     | Handler            | Description                       |
|--------|--------------|--------------------|-----------------------------------|
| 0xC2   | `JP NZ, a16` | `ExecuteJumpNzA16` | Jump when the Zero flag is clear  |
| 0xC3   | `JP a16`     | `ExecuteJumpA16`   | Unconditionally jump to `a16`     |
| 0xCA   | `JP Z, a16`  | `ExecuteJumpZA16`  | Jump when the Zero flag is set    |
| 0xD2   | `JP NC, a16` | `ExecuteJumpNcA16` | Jump when the Carry flag is clear |
| 0xDA   | `JP C, a16`  | `ExecuteJumpCA16`  | Jump when the Carry flag is set   |
| 0xE9   | `JP HL`      | `ExecuteJumpHl`    | Jump to the address in HL         |

The `a16` forms read a little-endian address operand. An unconditional jump and a taken conditional jump set the
program counter to that address; an untaken conditional jump continues at the following instruction. The absolute
jump forms are specified by `jump_a16_test.cpp` and `jump_conditional_a16_test.cpp`.

`JP HL` has no operand bytes and sets the program counter directly from HL. Its behavior is specified by
`jump_hl_test.cpp`.

### Return Instructions

| Opcode | Mnemonic | Handler        |
|--------|----------|----------------|
| 0xC0   | `RET NZ` | `ExecuteRetNz` |
| 0xC8   | `RET Z`  | `ExecuteRetZ`  |
| 0xC9   | `RET`    | `ExecuteRet`   |
| 0xD0   | `RET NC` | `ExecuteRetNc` |
| 0xD8   | `RET C`  | `ExecuteRetC`  |
| 0xD9   | `RETI`   | `ExecuteRetI`  |

`RET` pops the little-endian return address from the stack into the program counter and increments the stack pointer
twice. Conditional returns perform the pop only when their condition is met; otherwise, execution continues with the
next instruction. `RETI` also enables the master interrupt state. These behaviors are covered by `ret_test.cpp`,
`ret_conditional_test.cpp`, and `reti_test.cpp`.

### Call Instructions

| Opcode | Mnemonic       | Handler            |
|--------|----------------|--------------------|
| 0xC4   | `CALL NZ, a16` | `ExecuteCallNzA16` |
| 0xCC   | `CALL Z, a16`  | `ExecuteCallZA16`  |
| 0xCD   | `CALL a16`     | `ExecuteCallA16`   |
| 0xD4   | `CALL NC, a16` | `ExecuteCallNcA16` |
| 0xDC   | `CALL C, a16`  | `ExecuteCallCA16`  |

Each `CALL` reads the little-endian `a16` target. Unconditional calls, and conditional calls whose condition is met,
push the address following the operand onto the stack and set the program counter to the target. If a conditional
call's condition is not met, execution continues after the operand without changing the stack. These behaviors are
specified by `call_a16_test.cpp` and `call_conditional_a16_test.cpp`.

### Restart Instructions

| Opcode | Mnemonic  | Handler        | Vector |
|--------|-----------|----------------|--------|
| 0xC7   | `RST $00` | `ExecuteRst00` | 0x0000 |
| 0xCF   | `RST $08` | `ExecuteRst08` | 0x0008 |
| 0xD7   | `RST $10` | `ExecuteRst10` | 0x0010 |
| 0xDF   | `RST $18` | `ExecuteRst18` | 0x0018 |
| 0xE7   | `RST $20` | `ExecuteRst20` | 0x0020 |
| 0xEF   | `RST $28` | `ExecuteRst28` | 0x0028 |
| 0xF7   | `RST $30` | `ExecuteRst30` | 0x0030 |
| 0xFF   | `RST $38` | `ExecuteRst38` | 0x0038 |

Each `RST` pushes the address of the next instruction onto the stack, then sets the program counter to its fixed
vector.

### Interrupt Control Instructions

| Opcode | Mnemonic | Handler     | Description                                                |
|--------|----------|-------------|------------------------------------------------------------|
| 0xF3   | `DI`     | `ExecuteDi` | Disable the master interrupt state immediately             |
| 0xFB   | `EI`     | `ExecuteEi` | Request master-interrupt enable after the next instruction |

`EI` changes the master interrupt state to `PENDING`; CPU stepping promotes it to `ENABLED` after the complete next
instruction, including all of its M-cycles. `DI` changes the state to
`DISABLED` immediately and cancels a pending `EI` enable.

| Opcode(s)              | Mnemonic    | Description                                                      |
|------------------------|-------------|------------------------------------------------------------------|
| 0x18                   | `JR e8`     | Unconditionally jump by a signed 8-bit relative offset           |
| 0x20, 0x28, 0x30, 0x38 | `JR cc, e8` | Jump by a signed 8-bit relative offset when the condition is met |

`JR` reads its offset operand in M2. A taken jump uses M3 to add the offset to the low byte of the operand-end
program counter and adjust the high byte for signed overflow, then fetches from WZ in M4. An untaken conditional
jump fetches directly from the operand-end program counter in M3. The unconditional and conditional forms are
specified by `jump_relative_e8_test.cpp` and `jump_relative_conditional_e8_test.cpp`, respectively.

### Arithmetic Instructions

#### Addition

| Opcode(s)       | Mnemonic      | Handler                                                           | Description                  |
|-----------------|---------------|-------------------------------------------------------------------|------------------------------|
| 0x80-0x85, 0x87 | `ADD A, r`    | `ExecuteAddB`–`ExecuteAddL`, `ExecuteAddA` (via `mathetical_r.h`) | A = A + r (register operand) |
| 0x86            | `ADD A, (HL)` | `ExecuteAddAFromIndirectHL`                                       | A = A + value at HL          |
| 0xC6            | `ADD A, n`    | `ExecuteAddAn8`                                                   | A = A + n (immediate)        |

#### 16-bit Addition

| Opcode(s) | Mnemonic | Description |
|-----------|----------|-------------|
| 0x09, 0x19, 0x29, 0x39 | `ADD HL, rr` | HL = HL + BC/DE/HL/SP |

`ADD HL, rr` completes in two M-cycles. During M2, it adds the low bytes, stores the result in L, clears Subtract,
and updates HalfCarry and Carry from the carries out of bits 3 and 7. During M3/M1, it adds the high bytes plus the
M2 Carry, stores the result in H, clears Subtract, and updates HalfCarry and Carry from the carries out of bits 3 and
7. Zero is preserved throughout. The source register remains unchanged unless it is HL itself.

Opcode 0xE8, `ADD SP, e8`, adds a signed 8-bit immediate to SP in four M-cycles. It clears Zero, Subtract,
HalfCarry, and Carry before setting HalfCarry from bit 3 and Carry from bit 7 of the low-byte addition. The result
wraps to 16 bits; the signed extension affects the high byte of the result, while the flags use the immediate's
unsigned low-byte representation.

#### Addition with Carry

| Opcode(s)       | Mnemonic      | Handler                                                           | Description                           |
|-----------------|---------------|-------------------------------------------------------------------|---------------------------------------|
| 0x88-0x8D, 0x8F | `ADC A, r`    | `ExecuteAdcB`–`ExecuteAdcL`, `ExecuteAdcA` (via `mathetical_r.h`) | A = A + r + C flag (register operand) |
| 0x8E            | `ADC A, (HL)` | `ExecuteAdcAFromIndirectHL`                                       | A = A + value at HL + C flag          |
| 0xCE            | `ADC A, n`    | `ExecuteAdcAn8`                                                   | A = A + n + C flag                    |

Note: Explicit `(HL)` variants are implemented and tested: `ADD A,(HL)` (0x86) via `ExecuteAddAFromIndirectHL`,
`ADC A,(HL)` (0x8E) via `ExecuteAdcAFromIndirectHL`, `SUB A,(HL)` (0x96) via `ExecuteSubAFromIndirectHL`,
`XOR A,(HL)` (0xAE) via `ExecuteXorAFromIndirectHL`, `OR A,(HL)` (0xB6) via `ExecuteOrAFromIndirectHL`, and
`CP A,(HL)` (0xBE) via `ExecuteCpAFromIndirectHL`.

#### Subtraction

| Opcode(s)       | Mnemonic      | Handler                                                           | Description                  |
|-----------------|---------------|-------------------------------------------------------------------|------------------------------|
| 0x90-0x95, 0x97 | `SUB r`       | `ExecuteSubB`–`ExecuteSubL`, `ExecuteSubA` (via `mathetical_r.h`) | A = A - r (register operand) |
| 0x96            | `SUB A, (HL)` | `ExecuteSubAFromIndirectHL`                                       | A = A - value at HL          |
| 0xD6            | `SUB A, n`    | `ExecuteSubAn8`                                                   | A = A - n (immediate)        |

#### Subtraction with Borrow

| Opcode(s)       | Mnemonic      | Handler                                                           | Description                  |
|-----------------|---------------|-------------------------------------------------------------------|------------------------------|
| 0x98-0x9D, 0x9F | `SBC A, r`    | `ExecuteSbcB`–`ExecuteSbcL`, `ExecuteSbcA` (via `mathetical_r.h`) | A = A - r - C flag           |
| 0x9E            | `SBC A, (HL)` | `ExecuteSbcAFromIndirectHL`                                       | A = A - value at HL - C flag |
| 0xDE            | `SBC A, n`    | `ExecuteSbcAn8`                                                   | A = A - n - C flag           |

#### Compare

| Opcode(s) | Mnemonic     | Handler                    | Description                                                   |
|-----------|--------------|----------------------------|---------------------------------------------------------------|
| 0xB8-0xBD | `CP A, r`    | `ExecuteCpB`–`ExecuteCpL`  | Set subtraction flags for A - r without modifying A           |
| 0xBE      | `CP A, (HL)` | `ExecuteCpAFromIndirectHL` | Set subtraction flags for A - value at HL without modifying A |
| 0xBF      | `CP A, A`    | `ExecuteCpA`               | Set subtraction flags for A - A without modifying A           |
| 0xFE      | `CP A, n`    | `ExecuteCpAn8`             | Set subtraction flags for A - n without modifying A           |

#### Logical AND

| Opcode(s) | Mnemonic      | Handler                     | Description                  |
|-----------|---------------|-----------------------------|------------------------------|
| 0xA0-0xA5 | `AND A, r`    | `ExecuteAndB`–`ExecuteAndL` | A = A & r (register operand) |
| 0xA6      | `AND A, (HL)` | `ExecuteAndAFromIndirectHL` | A = A & value at HL          |
| 0xA7      | `AND A, A`    | `ExecuteAndA`               | A = A & A                    |
| 0xE6      | `AND A, n`    | `ExecuteAndAn8`             | A = A & n (immediate)        |

#### Logical XOR

| Opcode(s) | Mnemonic      | Handler                     | Description                  |
|-----------|---------------|-----------------------------|------------------------------|
| 0xA8-0xAD | `XOR A, r`    | `ExecuteXorB`–`ExecuteXorL` | A = A ^ r (register operand) |
| 0xAE      | `XOR A, (HL)` | `ExecuteXorAFromIndirectHL` | A = A ^ value at HL          |
| 0xAF      | `XOR A, A`    | `ExecuteXorA`               | A = A ^ A                    |
| 0xEE      | `XOR A, n`    | `ExecuteXorAn8`             | A = A ^ n (immediate)        |

All XOR forms set Zero only when the result is zero and clear Subtract, HalfCarry, and Carry.

#### Logical OR

| Opcode(s) | Mnemonic     | Handler                    | Description                   |
|-----------|--------------|----------------------------|-------------------------------|
| 0xB0-0xB5 | `OR A, r`    | `ExecuteOrB`–`ExecuteOrL`  | A = A \| r (register operand) |
| 0xB6      | `OR A, (HL)` | `ExecuteOrAFromIndirectHL` | A = A \| value at HL          |
| 0xB7      | `OR A, A`    | `ExecuteOrA`               | A = A \| A                    |
| 0xF6      | `OR A, n`    | `ExecuteOrAn8`             | A = A \| n (immediate)        |

`OR A, (HL)` reads the operand, yields for one M-cycle, then updates A. All OR forms set Zero only when the result
is zero and clear Subtract, HalfCarry, and Carry.

#### Increment/Decrement

| Opcode(s)                                | Mnemonic | Handler        | Description                        |
|------------------------------------------|----------|----------------|------------------------------------|
| 0x04, 0x0C, 0x14, 0x1C, 0x24, 0x2C, 0x3C | `INC r`  | `ExecuteIncR`  | r++                                |
| 0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x3D | `DEC r`  | `ExecuteDecR`  | r--                                |
| 0x34                                     | `INC (HL)` | `ExecuteIncIndirectHL` | Increment the byte at address HL; flags update as for `INC r` |
| 0x35                                     | `DEC (HL)` | `ExecuteDecIndirectHL` | Decrement the byte at address HL; flags update as for `DEC r` |
| 0x03, 0x13, 0x23, 0x33                   | `INC rr` | `ExecuteIncRR` | Increment 16-bit BC, DE, HL, or SP |
| 0x0B, 0x1B, 0x2B, 0x3B                   | `DEC rr` | `ExecuteDecRR` | Decrement 16-bit BC, DE, HL, or SP |

`INC (HL)` and `DEC (HL)` read the byte at HL, yield for one M-cycle, then write the updated byte back without changing
HL. They preserve Carry and update Zero, Subtract, and HalfCarry according to the 8-bit increment or decrement result.

The 16-bit `INC rr` and `DEC rr` instructions modify the selected register pair and do not modify CPU flags. Each
handler updates its register pair, yields for one M-cycle, then completes. `ExecuteIncRR` is instantiated as
`ExecuteIncBC`, `ExecuteIncDE`, `ExecuteIncHL`, and `ExecuteIncSP`; `ExecuteDecRR` is instantiated as
`ExecuteDecBC`, `ExecuteDecDE`, `ExecuteDecHL`, and `ExecuteDecSP`.

### Accumulator and Carry-Flag Instructions

| Opcode | Mnemonic | Handler       | Description                                                                           |
|--------|----------|---------------|---------------------------------------------------------------------------------------|
| 0x07   | `RLCA`   | `ExecuteRlca` | Rotate A left circularly; bit 7 moves to bit 0 and Carry                              |
| 0x17   | `RLA`    | `ExecuteRla`  | Rotate A left through Carry; old Carry moves to bit 0                                 |
| 0x0F   | `RRCA`   | `ExecuteRrca` | Rotate A right circularly; bit 0 moves to bit 7 and Carry                             |
| 0x1F   | `RRA`    | `ExecuteRra`  | Rotate A right through Carry; old Carry moves to bit 7                                |
| 0x27   | `DAA`    | `ExecuteDaa`  | Decimal-adjust A using the result and flags of the preceding BCD arithmetic operation |
| 0x2F   | `CPL`    | `ExecuteCpl`  | Complement every bit of A; set Subtract and HalfCarry, preserve Zero and Carry        |
| 0x37   | `SCF`    | `ExecuteScf`  | Set Carry; preserve Zero and clear Subtract and HalfCarry                             |
| 0x3F   | `CCF`    | `ExecuteCcf`  | Toggle Carry, preserve Zero, and clear Subtract and HalfCarry                         |

These instructions complete in their first handler resume, so they do not add an emulated M-cycle after opcode fetch.
The accumulator rotate instructions clear Zero, Subtract, and HalfCarry; Carry receives the bit shifted out of A. For
`RLA` and `RRA`, the previous Carry value is rotated into A. For `RLCA` and `RRCA`, the shifted-out bit wraps around
into A instead.
`CPL` replaces A with its bitwise complement, sets `N | H`, and preserves the existing Zero and Carry flags. `CCF`
first retains only Zero and Carry, then toggles Carry with the masked `Register::operator^=`.

`DAA` decimal-adjusts A after BCD arithmetic. When Subtract is clear, it adds `0x06` when HalfCarry is set or the
low nibble exceeds nine, and adds `0x60` when Carry is set or A exceeds `0x99`; the latter condition sets Carry.
When Subtract is set, it subtracts `0x06` when HalfCarry is set and `0x60` when Carry is set. It clears HalfCarry,
preserves Subtract and Carry, and sets Zero when the adjusted A is zero. DAA is specified by `daa_test.cpp`.

`SCF` retains the Zero flag, clears Subtract and HalfCarry, and sets Carry. Its behavior is specified by
`scf_test.cpp`.

## Unimplemented Instructions

Major categories not yet implemented:

- **Control flow**: STOP
- **Special**: HALT

## CB-Prefixed Instructions

Opcode `0xCB` selects the extended opcode table. The following byte is dispatched through a separate 256-entry table;
the CPU records that it has consumed the prefix, fetches the extended opcode on the next step, and selects its handler
from that table. `CreateExtendedOpcodeHandlers()` in
`extended_instruction_handlers/extended_opcode_handler_map.h` maps all 256 slots to concrete handlers;
`UnimplementedExtendedOpcode` remains defined but is not assigned to any slot.

All CB-prefixed instruction families have register and `(HL)` handlers. The `0x00–0x3F` range contains eight-opcode
groups for RLC, RRC, RL, RR, SLA, SRA, SWAP, and SRL, respectively. Each group orders its targets as B, C, D, E, H, L,
`(HL)`, A. BIT, RES, and SET use the same target order within each bit-index group.

Register handlers complete without yielding. Memory handlers first read the byte at HL into `zRegister` and yield.
`BIT (HL)` then updates flags and completes without a write. The other `(HL)` handlers compute and write the result,
then yield again before completion and the next opcode fetch. RL, RR, and RRC set Zero when their result is zero and
clear it otherwise, for both register and memory targets.

`BIT b, r` is implemented for register targets `A`, `B`, `C`, `D`, `E`, `H`, and `L`, and `BIT b, (HL)` is implemented
for the remaining slots in the `0x40–0x7F` range. Both forms test bit `b` without changing the target, set Zero when
the bit is clear, clear Subtract, set HalfCarry, and preserve Carry. The `(HL)` form reads the byte at HL and yields one
M-cycle before updating flags.

`SET b, r` is implemented for the same register targets in the `0xC0–0xFF` range. It sets the selected bit without
changing flags. `SET b, (HL)` reads the byte at HL, yields one M-cycle, then writes the updated byte back with flags
unchanged. `RES b, r` is implemented for the same register targets in the `0x80–0xBF` range; it clears the selected bit
without changing flags. `RES b, (HL)` reads the byte at HL, yields one M-cycle, clears the selected bit, then writes it
back without changing flags.

`RLC r` is implemented for register targets B, C, D, E, H, L, and A. It rotates the target left, moving bit 7 into bit
0 and Carry. It clears Subtract and HalfCarry, sets Zero when the rotated result is zero, and otherwise clears Zero.
`RLC (HL)` reads the byte at HL, yields one M-cycle, then writes the rotated result back to HL with the same flags.

`RRC r` rotates an 8-bit register right, moving bit 0 into bit 7 and Carry. It clears Subtract and HalfCarry, sets Zero
when the rotated result is zero, and otherwise clears Zero. `RRC (HL)` reads the byte at HL, yields one M-cycle, then
writes the rotated result back to HL with the same flags.

`RL r` rotates an 8-bit register left through Carry: the prior Carry value moves into bit 0 and bit 7 moves into Carry.
It clears Subtract and HalfCarry, and sets Zero when the result is zero. `RL (HL)` reads the byte at HL, yields one
M-cycle, then writes the rotated result back to HL with the same flags.

`RR r` rotates an 8-bit register right through Carry: the prior Carry value moves into bit 7 and bit 0 moves into Carry.
It clears Subtract and HalfCarry, and sets Zero when the result is zero. `RR (HL)` reads the byte at HL, yields one
M-cycle, then writes the rotated result back to HL with the same flags.

`SLA r` shifts an 8-bit register left, shifting zero into bit 0 and moving bit 7 into Carry. It clears Subtract and
HalfCarry, and sets Zero when the result is zero. `SLA (HL)` reads the byte at HL, yields one M-cycle, then writes the
shifted result back to HL with the same flags.

`SRA r` shifts an 8-bit register right while preserving bit 7, and moves bit 0 into Carry. It clears Subtract and
HalfCarry, and sets Zero when the result is zero. `SRA (HL)` reads the byte at HL, yields one M-cycle, then writes the
shifted result back to HL with the same flags.

`SRL r` shifts an 8-bit register right, shifts zero into bit 7, and moves bit 0 into Carry. It clears Subtract and
HalfCarry, and sets Zero when the result is zero. `SRL (HL)` follows the same memory read, yield, and writeback timing.

`SWAP r` exchanges the high and low nibbles of an 8-bit register. It clears Subtract, HalfCarry, and Carry, and sets
Zero when the result is zero. `SWAP (HL)` reads the byte at HL, yields one M-cycle, then writes the swapped result back
to HL with the same flags.

## Opcode Reference Table

The test project maintains the opcode-to-name table in
`emulatorlib/test/src/instruction_translation.cpp`, declared by
`emulatorlib/test/src/instruction_translation.h`. `CreateOpCodeLut()` is test support used to name
parameterized instruction cases; the runtime dispatch table remains in
`emulatorlib/src/instruction_handlers/opcode_handler_map.h`. Extended opcode names are maintained separately by
`CreateExtendedOpCodeLut()` and the runtime table in
`emulatorlib/src/extended_instruction_handlers/extended_opcode_handler_map.h`.

The test lookup tables and runtime opcode maps intentionally duplicate instruction identity but serve different
contracts. Test tables provide sanitized, unique identifiers accepted by Google Test parameterized-test naming (for
example, `LoadAFromB`). Runtime maps will grow canonical instruction metadata for execution and decompilation, including
assembly-display names such as `LD A, B`, instruction length, and operand kind (`e8`, `r`, `rr`, and so on). Do not derive
one table from the other: Google Test names cannot represent assembly syntax, and the two representations are expected to
diverge as runtime metadata expands.
