# Registers

`Register<T>` (`emulatorlib/include/emulatorlib/register.h`) stores its `value` as `T`. Value types own their
storage; reference types refer to externally owned storage. `RawType` removes references and cv-qualifiers from `T`.
Its mask controls selected writes and conversions. See [CPU architecture](02-cpu.md) for the operator summary.

| Alias | Type | Storage |
|-------|------|---------|
| `Register8Bit` | `Register<std::byte>` | Owned byte |
| `Register16Bit` | `Register<uint16_t>` | Owned 16-bit value |
| `Register8BitRef` | `Register<std::byte&>` | Referenced byte |
| `Register16BitRef` | `Register<uint16_t&>` | Referenced 16-bit value |

The referenced storage must outlive a reference register and any byte views derived from it. Both owned and
reference-backed 16-bit registers expose `LowerByteAsRegister()` and `UpperByteAsRegister()`, returning
`Register8BitRef` views into the same storage. Their masks come from the corresponding byte of the parent mask;
their `unmaskedBitValue` defaults to `ZERO` rather than inheriting the parent's setting. The implementation uses
the first byte of the object as the lower byte and therefore assumes little-endian storage.

`UnmaskedBitValue` is a scoped enum with underlying type `uint8_t`: `ZERO = 0` and `ONE = 1`.
The `unmaskedBitValue` member defaults to `ZERO` and is the third aggregate initializer.

## Masked reads

Bits excluded by `mask` are synthesized when converting the register to its value type:

- `unmaskedBitValue == UnmaskedBitValue::ZERO` (the default) reads excluded bits as `0`.
- `unmaskedBitValue == UnmaskedBitValue::ONE` reads excluded bits as `1`.

For example, an 8-bit register with backing value `0x00`, mask `0x0F`, and `unmaskedBitValue = UnmaskedBitValue::ONE` reads as `0xF0`. The conversion does not change backing storage. Assignment and masked compound assignments discard excluded bits.

The default preserves existing register behavior. IF uses mask `0x1F` with this option enabled, yielding `0xE0`
when no interrupt is requested. IE uses an unmasked owned register so its upper bits retain written values.
`PpuRegisters::stat` uses mask `0x7F` with this option enabled: its backing value starts at `0x00`, while conversion
and reads through the PPU return `0x80` until the lower bits are set. Writes retain only those lower seven bits.

The option affects conversion only: direct `.value` access, comparisons, post-increment/decrement, and diagnostic
printing still use backing storage. Arithmetic retains its existing mask behavior. Callers must not treat a
synthesized read-one bit as a stored request; interrupt selection checks only the five defined source bits.

`emulatorlib/test/src/masked_register_test.cpp` includes
`Read_WhenUnmaskedBitsDefaultToOne_ReturnsOnesForUnmaskedBits` for the conversion behavior.
