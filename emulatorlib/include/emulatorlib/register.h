/*
 * Copyright © 2026. Tim Herreijgers
 * Licensed using the MIT license
 */

#pragma once

#include "utilitylib/byte_utils.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace EmulatorLib
{

enum class UnmaskedBitValue : uint8_t
{
    ZERO = 0,
    ONE = 1
};

template <typename T>
struct Register
{
    using RawType = std::remove_cvref_t<T>;

    T value;
    RawType mask = static_cast<RawType>(UtilityLib::numeric_limits<RawType>::max());
    UnmaskedBitValue unmaskedBitValue = UnmaskedBitValue::ZERO;

    constexpr auto operator=(RawType t) -> Register&
    {
        value = (t & mask);
        return *this;
    }

    constexpr operator RawType() const noexcept
    {
        return static_cast<RawType>(
            (value & mask) | (unmaskedBitValue == UnmaskedBitValue::ONE ? static_cast<RawType>(~mask) : RawType{}));
    }

    [[nodiscard]] constexpr auto operator+(const RawType& other) const noexcept -> RawType
    {
        if constexpr (std::same_as<T, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            return static_cast<std::byte>(lhs + rhs) & mask;
        }
        else
        {
            return static_cast<RawType>((value & mask) + other) & mask;
        }
    }

    constexpr void operator+=(const RawType& other) noexcept
    {
        if constexpr (std::same_as<RawType, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            value = static_cast<std::byte>(lhs + rhs) & mask;
        }
        else
        {
            value = static_cast<RawType>((value & mask) + other) & mask;
        }
    }

    [[nodiscard]] constexpr auto operator-(const RawType& other) const noexcept -> T
    {
        if constexpr (std::same_as<RawType, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            return static_cast<std::byte>(lhs - rhs) & mask;
        }
        else
        {
            return static_cast<RawType>((value & mask) - other) & mask;
        }
    }

    constexpr void operator-=(const RawType& other) noexcept
    {
        if constexpr (std::same_as<RawType, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            value = static_cast<std::byte>(lhs - rhs) & mask;
        }
        else
        {
            value = static_cast<RawType>((value & mask) - other) & mask;
        }
    }

    constexpr auto operator++(int) noexcept -> RawType
    {
        return value++;
    }

    constexpr auto operator--(int) noexcept -> RawType
    {
        return value--;
    }

    constexpr auto operator&=(RawType other) noexcept -> Register<T>&
    {
        value &= other;
        value &= mask;
        return *this;
    }

    constexpr auto operator|=(RawType other) noexcept -> Register<T>&
    {
        value |= other;
        value &= mask;
        return *this;
    }

    constexpr auto operator^=(RawType other) noexcept -> Register<T>&
    {
        value ^= other;
        value &= mask;
        return *this;
    }

    [[nodiscard]] constexpr auto operator<=>(const Register<RawType>& other) const noexcept
    {
        return value <=> other.value;
    }

    [[nodiscard]] constexpr auto operator<=>(const RawType& other) const noexcept
    {
        return value <=> other;
    }

    [[nodiscard]]
    constexpr auto LowerByteAsRegister() const noexcept -> Register<std::byte&>
        requires std::same_as<RawType, std::uint16_t>
    {
        return Register<std::byte&>{*reinterpret_cast<std::byte *>(&value), static_cast<std::byte>(mask)};
    }

    [[nodiscard]]
    constexpr auto UpperByteAsRegister() const noexcept -> Register<std::byte&>
        requires std::same_as<RawType, std::uint16_t>
    {
        return Register<std::byte&>{*(reinterpret_cast<std::byte *>(&value) + 1), static_cast<std::byte>(mask >> 8)};
    }

    friend void PrintTo(const Register& reg, std::ostream * os)
    {
        *os << std::format("Register{{{}}}", reg.value);
    }
};

using Register16BitRef = Register<uint16_t&>;
using Register8BitRef = Register<std::byte&>;

using Register16Bit = Register<uint16_t>;
using Register8Bit = Register<std::byte>;

} // namespace EmulatorLib
