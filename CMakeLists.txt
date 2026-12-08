cmake_minimum_required(VERSION 3.18)

if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 15.0 CACHE STRING "Minimum macOS version")
endif()

project(DirectZob LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Optick's empty variadic event macro requires GNU extensions with GCC.
    set(CMAKE_CXX_EXTENSIONS ON)
endif()

option(DIRECTZOB_BUILD_EDITOR "Build the wxWidgets editor" ON)
option(DIRECTZOB_BUILD_TESTS "Build the Google Test suite" OFF)
option(DIRECTZOB_MACOS_METAL "Use MiniFB's Metal presentation backend on macOS" OFF)

if(DIRECTZOB_MACOS_METAL AND NOT APPLE)
    message(FATAL_ERROR "DIRECTZOB_MACOS_METAL is only supported on macOS.")
endif()

add_library(directzob_settings INTERFACE)
target_compile_definitions(directzob_settings INTERFACE
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:Release>:RELEASE>
)
# Gyp's Release configuration leaves assertions enabled.
if(MSVC)
    target_compile_options(directzob_settings INTERFACE /UNDEBUG)
else()
    target_compile_options(directzob_settings INTERFACE -UNDEBUG)
endif()

if(APPLE)
    enable_language(OBJC)
    if(CMAKE_OSX_ARCHITECTURES)
        if(NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
            message(FATAL_ERROR "The bundled macOS libraries require arm64.")
        endif()
    elseif(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
        message(FATAL_ERROR "The bundled macOS libraries require arm64; set CMAKE_OSX_ARCHITECTURES=arm64 when cross-compiling.")
    endif()
    set(native_platform macos/arm64)
    target_compile_definitions(directzob_settings INTERFACE MACOS _UNICODE UNICODE)
elseif(WIN32)
    if(NOT MSVC)
        message(FATAL_ERROR "The bundled Windows libraries require the MSVC toolchain.")
    endif()
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The bundled Windows libraries require x64.")
    endif()
    if(CMAKE_VS_PLATFORM_NAME AND NOT CMAKE_VS_PLATFORM_NAME STREQUAL "x64")
        message(FATAL_ERROR "The bundled Windows libraries require x64, not ${CMAKE_VS_PLATFORM_NAME}.")
    endif()
    if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID AND NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
        message(FATAL_ERROR "The bundled Windows libraries require an x64 compiler target.")
    endif()
    set(native_platform windows)
    target_compile_definitions(directzob_settings INTERFACE WINDOWS UNICODE FBXSDK_SHARED)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        message(FATAL_ERROR "The bundled Linux libraries require x86_64.")
    endif()
    set(native_platform linux)
    target_compile_definitions(directzob_settings INTERFACE LINUX __LINUX__ _UNICODE)
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

add_library(minifb STATIC
    dependencies/minifb/src/MiniFB_common.c
    dependencies/minifb/src/MiniFB_cpp.cpp
    dependencies/minifb/src/MiniFB_internal.c
    dependencies/minifb/src/MiniFB_timer.c
)
target_include_directories(minifb PUBLIC dependencies/minifb/include PRIVATE dependencies/minifb/src)
target_link_libraries(minifb PUBLIC directzob_settings)
if(APPLE)
    target_sources(minifb PRIVATE
        dependencies/minifb/src/macosx/MacMiniFB.m
        dependencies/minifb/src/macosx/OSXWindow.m
        dependencies/minifb/src/macosx/OSXView.m
        dependencies/minifb/src/macosx/OSXViewDelegate.m
    )
    if(DIRECTZOB_MACOS_METAL)
        target_compile_definitions(minifb PRIVATE USE_METAL_API)
    else()
        target_compile_definitions(minifb PRIVATE DO_NOT_USE_METAL_API)
    endif()
    foreach(framework Cocoa Metal GameKit WebKit IOKit StoreKit MetalKit)
        find_library(${framework}_FRAMEWORK ${framework} REQUIRED)
        target_link_libraries(minifb PUBLIC "${${framework}_FRAMEWORK}")
    endforeach()
    target_link_options(minifb INTERFACE "LINKER:-ObjC")
elseif(WIN32)
    target_sources(minifb PRIVATE dependencies/minifb/src/Windows/WinMiniFB.c)
    target_link_libraries(minifb PUBLIC user32 gdi32)
else()
    find_package(X11 REQUIRED)
    target_sources(minifb PRIVATE
        dependencies/minifb/src/MiniFB_linux.c
        dependencies/minifb/src/x11/X11MiniFB.c
    )
    target_link_libraries(minifb PUBLIC X11::X11)
endif()

add_library(tinyxml STATIC
    dependencies/tinyxml/tinystr.cpp
    dependencies/tinyxml/tinyxml.cpp
    dependencies/tinyxml/tinyxmlerror.cpp
    dependencies/tinyxml/tinyxmlparser.cpp
)
target_include_directories(tinyxml PUBLIC dependencies/tinyxml)
target_link_libraries(tinyxml PUBLIC directzob_settings)

foreach(dependency nanojpeg lodepng tga)
    add_library(${dependency} STATIC dependencies/${dependency}/${dependency}.cpp)
    target_include_directories(${dependency} PUBLIC dependencies/${dependency})
    target_link_libraries(${dependency} PUBLIC directzob_settings)
endforeach()

if(WIN32)
    set(native_libraries
        dependencies/reactphysics3d/lib/windows/Release/reactphysics3d.lib
        dependencies/gainput/lib/windows/gainput.lib
        dependencies/optick/lib/windows/OptickCore.lib
        dependencies/physfs/lib/windows/physfs.lib
        dependencies/tinygltf/lib/windows/tinygltf.lib
    )
    set(runtime_libraries
        dependencies/gainput/lib/windows/gainput.dll
        dependencies/optick/lib/windows/OptickCore.dll
        dependencies/physfs/lib/windows/physfs.dll
    )
    foreach(library IN LISTS runtime_libraries)
        if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${library}")
            message(FATAL_ERROR "Missing bundled runtime library: ${library}")
        endif()
    endforeach()
else()
    set(native_libraries
        dependencies/reactphysics3d/lib/${native_platform}/libreactphysics3d.a
        dependencies/gainput/lib/${native_platform}/libgainputstatic.a
        dependencies/optick/lib/${native_platform}/libOptickCore.a
        dependencies/physfs/lib/${native_platform}/libphysfs.a
        dependencies/tinygltf/lib/${native_platform}/libtinygltf.a
    )
endif()

set(native_library_paths)
foreach(library IN LISTS native_libraries)
    set(library_path "${CMAKE_CURRENT_SOURCE_DIR}/${library}")
    if(NOT EXISTS "${library_path}")
        message(FATAL_ERROR "Missing bundled native library: ${library_path}")
    endif()
    list(APPEND native_library_paths "${library_path}")
endforeach()

find_package(Threads REQUIRED)

add_library(DirectZobEngine STATIC
    DirectZobEngine/DirectZob.cpp
    DirectZobEngine/ZobMaterial.cpp
    DirectZobEngine/Mesh.cpp
    DirectZobEngine/SceneLoader.cpp
    DirectZobEngine/Sprite.cpp
    DirectZobEngine/Rendering/Engine.cpp
    DirectZobEngine/Rendering/Rasterizer.cpp
    DirectZobEngine/Rendering/Color.cpp
    DirectZobEngine/Rendering/Text2D.cpp
    DirectZobEngine/Rendering/ZobFont.cpp
    DirectZobEngine/Rendering/ZobTexture.cpp
    DirectZobEngine/Rendering/Triangle.cpp
    DirectZobEngine/Rendering/ZobMatrix2x2.cpp
    DirectZobEngine/Rendering/ZobMatrix4x4.cpp
    DirectZobEngine/Rendering/ZobVector2.cpp
    DirectZobEngine/Rendering/ZobVector3.cpp
    DirectZobEngine/ZobObjects/ZobEntity.cpp
    DirectZobEngine/ZobObjects/ZobObject.cpp
    DirectZobEngine/ZobObjects/Light.cpp
    DirectZobEngine/ZobObjects/Camera.cpp
    DirectZobEngine/Managers/ZobHUDManager.cpp
    DirectZobEngine/Managers/ZobObjectManager.cpp
    DirectZobEngine/Managers/MaterialManager.cpp
    DirectZobEngine/Managers/CameraManager.cpp
    DirectZobEngine/Managers/LightManager.cpp
    DirectZobEngine/Managers/MeshManager.cpp
    DirectZobEngine/Managers/ZobInputManager.cpp
    DirectZobEngine/ZobPhysic/ZobPhysicsEngine.cpp
    DirectZobEngine/ZobPhysic/ZobPhysicComponent.cpp
    DirectZobEngine/ZobCameraController/ZobCameraController.cpp
    DirectZobEngine/ZobCameraController/ZobCameraControllerFollowCar.cpp
    DirectZobEngine/ZobCameraController/ZobCameraControllerOrbital.cpp
    DirectZobEngine/ZobCameraController/ZobCameraControllerFPS.cpp
    DirectZobEngine/Components/ZobComponentFactory.cpp
    DirectZobEngine/Components/ZobComponent.cpp
    DirectZobEngine/Components/ZobComponentCar.cpp
    DirectZobEngine/Components/ZobComponentLight.cpp
    DirectZobEngine/Components/ZobComponentRotator.cpp
    DirectZobEngine/Components/GraphicComponents/ZobComponentMesh.cpp
    DirectZobEngine/Components/GraphicComponents/ZobComponentSprite.cpp
    DirectZobEngine/Components/GraphicComponents/ZobComponentSkybox.cpp
    DirectZobEngine/Components/PhysicComponents/ZobComponentPhysicShape.cpp
    DirectZobEngine/Components/PhysicComponents/ZobComponentPhysicBox.cpp
    DirectZobEngine/Components/PhysicComponents/ZobComponentPhysicCapsule.cpp
    DirectZobEngine/Components/PhysicComponents/ZobComponentPhysicSphere.cpp
    DirectZobEngine/Components/PhysicComponents/ZobComponentPhysicMesh.cpp
    DirectZobEngine/Components/HudComponents/ZobComponentText.cpp
    DirectZobEngine/Components/HudComponents/ZobComponentImage.cpp
    DirectZobEngine/Misc/ZobVariablesExposer.cpp
    DirectZobEngine/Misc/ZobFilePath.cpp
    DirectZobEngine/Misc/ZobGeometryHelper.cpp
    DirectZobEngine/Components/GameComponents/Bullet.cpp
    DirectZobEngine/Components/GameComponents/Canon.cpp
)
target_include_directories(DirectZobEngine PUBLIC
    .
    dependencies/reactphysics3d/include
    dependencies/gainput/include
    dependencies/physfs/include
    dependencies/tinygltf/include
)
target_link_libraries(DirectZobEngine PUBLIC
    directzob_settings minifb tinyxml nanojpeg lodepng tga
    ${native_library_paths} Threads::Threads ${CMAKE_DL_LIBS}
)
if(NOT WIN32)
    find_package(ZLIB REQUIRED)
    find_package(LibXml2 REQUIRED)
    target_link_libraries(DirectZobEngine PUBLIC ZLIB::ZLIB LibXml2::LibXml2)
endif()

function(directzob_copy_runtime target)
    if(WIN32)
        foreach(library IN LISTS runtime_libraries)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/${library}" "$<TARGET_FILE_DIR:${target}>"
                VERBATIM)
        endforeach()
    endif()
endfunction()

add_executable(DirectZobExe DirectZobExe/main.cpp)
target_link_libraries(DirectZobExe PRIVATE DirectZobEngine)
directzob_copy_runtime(DirectZobExe)

if(DIRECTZOB_BUILD_EDITOR)
    find_package(wxWidgets 3.2 REQUIRED COMPONENTS core base xrc richtext html xml)
    include(${wxWidgets_USE_FILE})
    set(directzob_editor_sources
        DirectZobEditorWx/MainWindow.cpp
        DirectZobEditorWx/MainWindowInterface.cpp
        DirectZobEditorWx/ZobEditorManager.cpp
        DirectZobEditorWx/EditorHistory.cpp
        DirectZobEditorWx/Inspector.cpp
        DirectZobEditorWx/ZobControls.cpp
        DirectZobEditorWx/Dialogs.cpp
        DirectZobEditorWx/DialogsInterface.cpp
    )
    add_executable(DirectZobEditor DirectZobEditorWx/directZobEditor.cpp ${directzob_editor_sources})
    if(WIN32)
        set_target_properties(DirectZobEditor PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
    target_link_libraries(DirectZobEditor PRIVATE DirectZobEngine ${wxWidgets_LIBRARIES})
    directzob_copy_runtime(DirectZobEditor)
endif()

if(DIRECTZOB_BUILD_TESTS)
    enable_testing()
    find_package(GTest 1.10 REQUIRED)
    if(TARGET GTest::gtest)
        set(gtest_target GTest::gtest)
    else()
        set(gtest_target GTest::GTest)
    endif()
    add_executable(DirectZobEngine_unittests DirectZobEngine_unittests/test.cpp)
    target_link_libraries(DirectZobEngine_unittests PRIVATE DirectZobEngine ${gtest_target})
    target_compile_definitions(DirectZobEngine_unittests PRIVATE DIRECTZOB_CMAKE_TESTS)
    directzob_copy_runtime(DirectZobEngine_unittests)
    add_test(NAME DirectZobEngine_unittests COMMAND DirectZobEngine_unittests)
    set_tests_properties(DirectZobEngine_unittests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    if(DIRECTZOB_BUILD_EDITOR)
        add_executable(DirectZobEditor_p0tests DirectZobEngine_unittests/EditorP0.cpp ${directzob_editor_sources})
        target_link_libraries(DirectZobEditor_p0tests PRIVATE DirectZobEngine ${wxWidgets_LIBRARIES})
        directzob_copy_runtime(DirectZobEditor_p0tests)
        add_test(NAME DirectZobEditor_p0tests COMMAND DirectZobEditor_p0tests)
        set_tests_properties(DirectZobEditor_p0tests PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" TIMEOUT 60)
    endif()
endif()

message(STATUS "FBX support is disabled in this CMake configuration.")
