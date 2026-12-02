#include "pch.h"
#include "../DirectZobEngine/DirectZob.h"
#include "tests/ZOBGUID.h"
#include "tests/ZobVector3.h"
#include "tests/ZobMatrix4x4.h"
#include "tests/ZobObject.h"
#include "tests/Mesh.h"
#include "tests/SceneLoader.h"
#include "tests/RegressionP0.h"
#include "tests/RegressionP1.h"

int main(int argc, char** argv)
{
    DirectZob* d = new DirectZob();
    d->Init(NULL, 64, 64, false);
    DirectZob::SetLogLevel(DirectZob::eDirectZobLogLevel_error);
    ::testing::InitGoogleTest(&argc, argv);
    int result = RUN_ALL_TESTS();
    delete d;
    return result;
}