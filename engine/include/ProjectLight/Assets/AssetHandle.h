#pragma once

#include <cstdint>

#include "ProjectLight/Core/UUID.h"

namespace ProjectLight
{
    class AssetHandle
    {
    public:
        constexpr AssetHandle() noexcept : m_ID(0) {}
        explicit constexpr AssetHandle(std::uint64_t value) noexcept : m_ID(value) {}

        [[nodiscard]] static AssetHandle Generate() {
            return AssetHandle{UUID{}.GetValue()};
        }
        [[nodiscard]] constexpr bool IsValid() const noexcept {
            return m_ID.IsValid();
        }
        [[nodiscard]] constexpr std::uint64_t GetValue() const noexcept {
            return m_ID.GetValue();
        }
        friend bool operator==(const AssetHandle&, const AssetHandle&) = default;

    private:
        UUID m_ID;
    };
}
