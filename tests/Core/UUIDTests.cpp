#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <type_traits>
#include <unordered_set>

#include "ProjectLight/Assets/AssetHandle.h"
#include "ProjectLight/Core/UUID.h"

namespace ProjectLight
{
    TEST(UUIDTests, GeneratedUUIDIsValid) {
        const UUID uuid;

        EXPECT_TRUE(uuid.IsValid());
        EXPECT_NE(uuid.GetValue(), 0);
    }

    TEST(UUIDTests, ExplicitValueIsPreserved) {
        constexpr std::uint64_t value = 42;
        constexpr UUID uuid{value};

        static_assert(uuid.IsValid());
        static_assert(uuid.GetValue() == value);
        EXPECT_EQ(uuid, UUID{value});
    }

    TEST(UUIDTests, ZeroIsReservedAsInvalid) {
        constexpr UUID uuid{0};

        static_assert(!uuid.IsValid());
        EXPECT_EQ(uuid.GetValue(), 0);
    }

    TEST(UUIDTests, GeneratedUUIDsAreUniqueWithinProcess) {
        constexpr std::size_t count = 10'000;
        std::unordered_set<std::uint64_t> values;
        values.reserve(count);

        for (std::size_t index = 0; index < count; ++index) {
            const UUID uuid;
            ASSERT_TRUE(values.insert(uuid.GetValue()).second);
        }

        EXPECT_EQ(values.size(), count);
    }

    TEST(AssetHandleTests, DefaultAndZeroHandlesAreInvalid) {
        constexpr AssetHandle defaultHandle;
        constexpr AssetHandle zeroHandle{0};

        static_assert(!defaultHandle.IsValid());
        static_assert(!zeroHandle.IsValid());
        EXPECT_EQ(defaultHandle, zeroHandle);
        EXPECT_EQ(defaultHandle.GetValue(), 0);
    }

    TEST(AssetHandleTests, GeneratedHandlesAreValidAndDistinct) {
        const AssetHandle first = AssetHandle::Generate();
        const AssetHandle second = AssetHandle::Generate();

        EXPECT_TRUE(first.IsValid());
        EXPECT_TRUE(second.IsValid());
        EXPECT_NE(first, second);
    }

    TEST(AssetHandleTests, NumericValueCanRestoreTheSameIdentity) {
        const AssetHandle original = AssetHandle::Generate();
        const std::uint64_t storedValue = original.GetValue();
        const AssetHandle restored{storedValue};

        EXPECT_EQ(restored.GetValue(), storedValue);
        EXPECT_EQ(restored, original);
        EXPECT_NE(restored, AssetHandle::Generate());
    }

    TEST(AssetHandleTests, IsDistinctFromAnEntityUUIDAndAnInteger) {
        static_assert(!std::is_same_v<AssetHandle, UUID>);
        static_assert(!std::is_convertible_v<UUID, AssetHandle>);
        static_assert(!std::is_convertible_v<std::uint64_t, AssetHandle>);
    }
}
