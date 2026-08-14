// tests/test_version.cpp
#include <gtest/gtest.h>
#include "nocturne/version.h"

TEST(Version, ConstantsDefined) {
    EXPECT_GE(NOCTURNE_VERSION_MAJOR, 0);
    EXPECT_GE(NOCTURNE_VERSION_MINOR, 0);
    EXPECT_GE(NOCTURNE_VERSION_PATCH, 0);
}

TEST(Version, Is_0_1_0) {
    EXPECT_EQ(NOCTURNE_VERSION_MAJOR, 0);
    EXPECT_EQ(NOCTURNE_VERSION_MINOR, 1);
    EXPECT_EQ(NOCTURNE_VERSION_PATCH, 0);
}
