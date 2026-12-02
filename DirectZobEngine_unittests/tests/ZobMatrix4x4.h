#include <gtest/gtest.h>
#include "../../DirectZobEngine/DirectZob.h"
#include "../../DirectZobEngine/Rendering/ZobMatrix4x4.h"


TEST(ZobMatrix4x4, Constructor)
{
    ZobMatrix4x4 m;
    EXPECT_EQ((m == ZobMatrix4x4::IdentityMatrix), true);
}

TEST(ZobMatrix4x4, Assignment)
{
    ZobMatrix4x4 m;
    float k = 0;
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            m(i, j) = k;
            k++;
        }
    }
    k = 0;
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            EXPECT_EQ(m(i, j), k);
            k++;
        }
    } 
}

TEST(ZobMatrix4x4, Mul)
{
    ZobMatrix4x4 m;
    m.Mul(&ZobMatrix4x4::IdentityMatrix);
    EXPECT_EQ((m == ZobMatrix4x4::IdentityMatrix), true);
}

TEST(ZobMatrix4x4, ComposeAndInvertTransform)
{
    ZobMatrix4x4 translation;
    translation.SetPosition(10, -4, 5);
    ZobMatrix4x4 rotation;
    rotation.SetRotation(0, 0, 90);
    ZobMatrix4x4 scale;
    scale.SetScale(2, 3, 4);
    translation.Mul(&rotation);
    translation.Mul(&scale);

    ZobVector3 point(1, 2, 3);
    translation.Mul(&point);
    EXPECT_NEAR(point.x, 4.0f, 0.00001f);
    EXPECT_NEAR(point.y, -2.0f, 0.00001f);
    EXPECT_NEAR(point.z, 17.0f, 0.00001f);
    EXPECT_NEAR(point.w, 1.0f, 0.00001f);

    ZobMatrix4x4 inverse;
    ZobMatrix4x4::InvertMatrix4(translation, inverse);
    inverse.Mul(&point);
    EXPECT_NEAR(point.x, 1.0f, 0.00001f);
    EXPECT_NEAR(point.y, 2.0f, 0.00001f);
    EXPECT_NEAR(point.z, 3.0f, 0.00001f);
    EXPECT_NEAR(point.w, 1.0f, 0.00001f);
    translation.Mul(&inverse);
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            EXPECT_NEAR(translation.GetValue(row, column), row == column ? 1.0f : 0.0f, 0.00001f);
}