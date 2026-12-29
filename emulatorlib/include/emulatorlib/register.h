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
    using Type = std::remove_cvref_t<T>;

    T value;
    Type mask = static_cast<Type>(UtilityLib::numeric_limits<Type>::max());
    UnmaskedBitValue unmaskedBitValue = UnmaskedBitValue::ZERO;

    constexpr auto operator=(Type t) -> Register&
    {
        value = (t & mask);
        return *this;
    }

    constexpr operator Type() const noexcept
    {
        return static_cast<Type>((value & mask)
                                 | (unmaskedBitValue == UnmaskedBitValue::ONE ? static_cast<Type>(~mask) : Type{}));
    }

    [[nodiscard]] constexpr auto operator+(const Type& other) const noexcept -> Type
    {
        if constexpr (std::same_as<T, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            return static_cast<std::byte>(lhs + rhs) & mask;
        }
        else
        {
            return static_cast<Type>((value & mask) + other) & mask;
        }
    }

    constexpr void operator+=(const Type& other) noexcept
    {
        if constexpr (std::same_as<Type, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            value = static_cast<std::byte>(lhs + rhs) & mask;
        }
        else
        {
            value = static_cast<Type>((value & mask) + other) & mask;
        }
    }

    [[nodiscard]] constexpr auto operator-(const Type& other) const noexcept -> Type
    {
        if constexpr (std::same_as<Type, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            return static_cast<std::byte>(lhs - rhs) & mask;
        }
        else
        {
            return static_cast<Type>((value & mask) - other) & mask;
        }
    }

    constexpr void operator-=(const Type& other) noexcept
    {
        if constexpr (std::same_as<Type, std::byte>)
        {
            const auto lhs = std::to_integer<unsigned int>(value & mask);
            const auto rhs = std::to_integer<unsigned int>(other);
            value = static_cast<std::byte>(lhs - rhs) & mask;
        }
        else
        {
            value = static_cast<Type>((value & mask) - other) & mask;
        }
    }

    constexpr auto operator++(int) noexcept -> Type
    {
        return value++;
    }

    constexpr auto operator--(int) noexcept -> Type
    {
        return value--;
    }

    constexpr auto operator&=(Type other) noexcept -> Register<T>&
    {
        value &= other;
        value &= mask;
        return *this;
    }

    constexpr auto operator|=(Type other) noexcept -> Register<T>&
    {
        value |= other;
        value &= mask;
        return *this;
    }

    constexpr auto operator^=(Type other) noexcept -> Register<T>&
    {
        value ^= other;
        value &= mask;
        return *this;
    }

    [[nodiscard]] constexpr auto operator<=>(const Register<T>& other) const noexcept
    {
        return value <=> other.value;
    }

    [[nodiscard]] constexpr auto operator<=>(const Type& other) const noexcept
    {
        return value <=> other;
    }

    [[nodiscard]]
    constexpr auto LowerByteAsRegister() const noexcept -> Register<std::byte&>
        requires std::same_as<Type, std::uint16_t>
    {
        return Register<std::byte&>{*reinterpret_cast<std::byte *>(&value), static_cast<std::byte>(mask)};
    }

    [[nodiscard]]
    constexpr auto LowerByteAsRegister() noexcept -> Register<std::byte&>
        requires std::same_as<Type, std::uint16_t>
    {
        return Register<std::byte&>{*reinterpret_cast<std::byte *>(&value), static_cast<std::byte>(mask)};
    }

    [[nodiscard]]
    constexpr auto UpperByteAsRegister() const noexcept -> Register<std::byte&>
        requires std::same_as<Type, std::uint16_t>
    {
        return Register<std::byte&>{*(reinterpret_cast<std::byte *>(&value) + 1), static_cast<std::byte>(mask >> 8)};
    }

    [[nodiscard]]
    constexpr auto UpperByteAsRegister() noexcept -> Register<std::byte&>
        requires std::same_as<Type, std::uint16_t>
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
