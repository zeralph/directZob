#include <gtest/gtest.h>
#include "../../DirectZobEngine/DirectZob.h"
#include "../../DirectZobEngine/Rendering/ZobVector3.h"


TEST(ZobVector3, Constructor)
{
    ZobVector3 z;
    EXPECT_EQ(0, z.x);
    EXPECT_EQ(0, z.y);
    EXPECT_EQ(0, z.z);
    EXPECT_EQ(1, z.w);
}

TEST(ZobVector3, ArithmeticAndNormalization)
{
    const ZobVector3 a(3, 4, 0);
    const ZobVector3 b(-2, 1, 5);
    const ZobVector3 sum = a + b;
    EXPECT_FLOAT_EQ(sum.x, 1);
    EXPECT_FLOAT_EQ(sum.y, 5);
    EXPECT_FLOAT_EQ(sum.z, 5);
    EXPECT_FLOAT_EQ(ZobVector3::Dot(&a, &b), -2);
    const ZobVector3 cross = ZobVector3::Cross(&a, &b);
    EXPECT_FLOAT_EQ(cross.x, 20);
    EXPECT_FLOAT_EQ(cross.y, -15);
    EXPECT_FLOAT_EQ(cross.z, 11);

    ZobVector3 normalized = a;
    normalized.Normalize();
    EXPECT_NEAR(normalized.x, 0.6f, 0.000001f);
    EXPECT_NEAR(normalized.y, 0.8f, 0.000001f);
    EXPECT_NEAR(normalized.z, 0.0f, 0.000001f);
    EXPECT_NEAR(normalized.sqrtLength(), 1.0f, 0.000001f);
}