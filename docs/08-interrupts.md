# Interrupt Subsystem

## Ownership and Interfaces

Public headers live in `emulatorlib/include/emulatorlib/interrupt/`:

- `interrupt.h`: `Interrupt` contains bit-mask values `VBlank`, `Lcd`, `Timer`, `Serial`, and `Joypad`.
- `interrupt_requestable.h`: `InterruptRequestable` exposes `RequestInterrupt(Interrupt) noexcept` for producers.
- `interrupt_acknowedgable.h`: `InterruptAcknowledgeable` exposes `Acknowledge(Interrupt) noexcept` and
  `HighestPriorityPending() const -> std::optional<Interrupt>` for the CPU. The filename is currently spelled
  `acknowedgable`; the class is spelled `Acknowledgeable`.
- `interrupt_controller.h`: `InterruptController` implements both interfaces and `AddressBusAddressable`.

The controller owns IE and IF. The CPU owns `masterInterruptState` (IME) and interrupt-entry execution.
`Cpu` takes `AddressBus&` and `InterruptAcknowledgeable&`; the controller must also be registered with the bus
to expose its registers to software. Both `main.cpp` and interrupt integration tests use this wiring. The former
constructs one controller alongside the cartridge and work RAM and shares it with the bus and CPU.

## Controller Behavior

Implementation: `emulatorlib/src/interrupt/interrupt_controller.cpp`.

| Address | Register | Current behavior |
|---------|----------|------------------|
| `0xFF0F` | IF, requested interrupts | Stores bits 0–4; bits 5–7 read as ones; initially reads `0xE0` |
| `0xFFFF` | IE, enabled interrupts | Stores and returns the full written byte; initially zero |

Unrelated writes are ignored and unrelated reads return zero for compatibility with the OR-combining bus.
`RequestInterrupt` sets a source bit in IF independently of IE or IME. `Acknowledge` clears only that source bit.
Requests coalesce; there is no event queue or signal-edge tracking. Future peripherals must request on the
appropriate signal edge, rather than repeatedly requesting while their signal remains asserted.

IF uses an owned `Register8Bit` with mask `0x1F` and `unmaskedBitValue = UnmaskedBitValue::ONE`; IE uses an
owned `Register8Bit` with the full-byte default mask.
See [Registers](09-registers.md) for synthesized read bits.

`HighestPriorityPending` examines IE AND IF without consuming the request, checking the five supported sources in
priority order. If none is set, it returns `std::nullopt`, including when only bits 5–7 of IE are set.
Those upper bits remain readable but cannot select an interrupt. Priority and entry destinations are:

| Source | Mask | Vector |
|--------|------|--------|
| `VBlank` | `0x01` | `0x0040` |
| `Lcd` | `0x02` | `0x0048` |
| `Timer` | `0x04` | `0x0050` |
| `Serial` | `0x08` | `0x0058` |
| `Joypad` | `0x10` | `0x0060` |

The query is `const`; its interface does not currently declare `noexcept`, although the controller implementation
does not throw.

## CPU Entry Sequence

`emulatorlib/src/cpu.cpp` selects an entry handler when IME is enabled, after fetching the next base opcode and
incrementing PC. It replaces the fetched instruction's coroutine; source selection and acknowledgement happen
inside the entry coroutine.
The extended-opcode selection path returns before this check, so it does not dispatch between the CB prefix and
its extended instruction.

`emulatorlib/src/interrupt/interrupt_handler.h` supplies a shared entry coroutine; `GetInterruptAddress` in
`interrupt_handler.cpp` maps the selected source to its vector, or no source to `0x0000`.
Starting with the step after selection, its current sequence is:

| Step | Action |
|------|--------|
| 1 | Decrement PC to undo the discarded opcode fetch; yield |
| 2 | Decrement SP; yield |
| 3 | Write the high PC byte at SP, decrement SP; yield |
| 4 | Clear IME, query pending interrupts, write the low PC byte at SP, select the vector and acknowledge the selected source; yield |
| 5 | Complete the coroutine; the CPU fetches the vector opcode and increments PC |

This describes the emulator's current scheduling, not a claim of complete hardware timing accuracy.

Pending selection occurs after resuming from the high-byte push, before the low-byte write. This includes requests
arriving between those steps and observes an IE change caused by the high-byte push, while a low-byte write to IE
cannot change the selected source. The regression test
`VBlankRequestedAfterHighBytePush_HandlesVBlankBeforeJoypad` checks late VBlank selection and preservation of the
Joypad request. This M-cycle model does not resolve peripheral events within a single step.

## Known Accuracy Gaps

- EI promotion occurs on handler completion, including completion of the CB-prefix handler, rather than exclusively
  on full instruction completion. Extended-opcode dispatch currently skips the interrupt check, but the IME state
  becomes enabled early; test this explicitly when changing the scheduler.
- HALT/STOP remain unimplemented. HALT wake-up, the HALT bug, and interaction with EI are not covered.
- Peripheral timing and model-specific boot state are not implemented. Zero-initialized backing storage plus IF
  read-one bits is not a complete hardware post-boot state model.
- IE and IF are queried together before the low-byte push. This models the current M-cycle regression cases,
  not separate hardware latch timing or simultaneous peripheral/register-write conflicts within a cycle.

## Validation

See [Testing](06-testing.md) for the three interrupt test files and shared mock. Coverage includes source masks,
IF/IE readback, request/acknowledgement behavior, priority, high-bit-only IE, entry for each vector, IME clearing,
late VBlank selection with Joypad preserved, and cancellation when requests are cleared or disabled between steps.

Remaining additions include stack-write-induced IE changes (`ie_push`), EI followed by a CB-prefixed instruction,
a full stack-backed RETI round trip, and peripheral conflicts within a cycle. HALT integration requires its own
instruction tests. Hardware acceptance ROMs have not been run as part of this change.

## Hardware References

- [Pan Docs: Interrupts](https://github.com/gbdev/pandocs/blob/master/src/Interrupts.md): IME, priority, vectors, and entry timing.
- [Pan Docs: HALT](https://github.com/gbdev/pandocs/blob/master/src/halt.md): wake-up conditions and HALT bug.
- [Mooneye `ie_push` acceptance test](https://github.com/Gekkio/mooneye-test-suite/blob/main/acceptance/interrupts/ie_push.s):
  dispatch cancellation and source changes, with results verified on multiple Game Boy models.
- [SameBoy memory implementation](https://github.com/LIJI32/SameBoy/blob/master/Core/memory.c): IF readback forces bits 5–7 high.
