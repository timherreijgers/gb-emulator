# Registers

`Register<T>` (`emulatorlib/include/emulatorlib/register.h`) is a non-owning view over backing storage
(`Register8Bit` uses `std::byte`, `Register16Bit` uses `uint16_t`). Its mask controls selected writes and conversions.
See [CPU architecture](02-cpu.md) for the operator summary.

`UnmaskedBitValue` is a scoped enum with underlying type `uint8_t`: `ZERO = 0` and `ONE = 1`.
The `unmaskedBitValue` member defaults to `ZERO` and is the third aggregate initializer.

## Masked reads

Bits excluded by `mask` are synthesized when converting the view to its value type:

- `unmaskedBitValue == UnmaskedBitValue::ZERO` (the default) reads excluded bits as `0`.
- `unmaskedBitValue == UnmaskedBitValue::ONE` reads excluded bits as `1`.

For example, an 8-bit register with backing value `0x00`, mask `0x0F`, and `unmaskedBitValue = UnmaskedBitValue::ONE` reads as `0xF0`. The conversion does not change backing storage. Assignment and masked compound assignments discard excluded bits.

The default preserves existing register behavior. IF uses mask `0x1F` with this option enabled, yielding `0xE0`
when no interrupt is requested. IE remains a plain byte so its upper bits retain written values.

The option affects conversion only: direct `.value` access, comparisons, post-increment/decrement, and diagnostic
printing still use backing storage. Arithmetic retains its existing mask behavior. Callers must not treat a
synthesized read-one bit as a stored request; interrupt selection checks only the five defined source bits.

`emulatorlib/test/src/masked_register_test.cpp` includes
`Read_WhenUnmaskedBitsDefaultToOne_ReturnsOnesForUnmaskedBits` for the conversion behavior.
