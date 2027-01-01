# WWAudio needs the headers of the Miles sound library, which builds with another sound library don't have.
set(RTS_TESTS_MILES ON)
if(SAGE_USE_MINIAUDIO OR SAGE_USE_OPENAL)
    set(RTS_TESTS_MILES OFF)
endif()

# Every test runs in a process of its own, so that a test that hangs is named and doesn't keep the others from running.
# The full path, because Windows takes cmake/googletest.cmake of this project for the same name.
include(${CMAKE_ROOT}/Modules/GoogleTest.cmake)
function(rts_discover_tests target)
    gtest_discover_tests(${target}
        TEST_PREFIX "${target}."
        DISCOVERY_MODE PRE_TEST
        DISCOVERY_TIMEOUT 60
        PROPERTIES TIMEOUT 60
    )
endfunction()

add_subdirectory(Dependencies)
add_subdirectory(Core)

if(RTS_BUILD_ZEROHOUR)
    add_executable(z_googletest
        Core/GameEngine/Common/ReplayRecordsTest.cpp
        Core/GameEngine/GameLogic/AIDoomedBuildingTest.cpp
        Core/GameEngine/GameLogic/AILostAttacksTest.cpp
        Core/GameEngine/GameLogic/AILostBuildersTest.cpp
        Core/GameEngine/GameLogic/AIMoneyModeTest.cpp
        Core/GameEngine/GameNetwork/LobbyTest.cpp
    )
    target_link_libraries(z_googletest PRIVATE
        corei_googletest
        z_gameenginedevice
        $<$<BOOL:${RTS_TESTS_MILES}>:z_wwaudio>
        zi_always
    )
    rts_discover_tests(z_googletest)
endif()

if(RTS_BUILD_GENERALS)
    add_executable(g_googletest)
    target_link_libraries(g_googletest PRIVATE
        corei_googletest
        g_gameenginedevice
        $<$<BOOL:${RTS_TESTS_MILES}>:g_wwaudio>
        gi_always
    )
    rts_discover_tests(g_googletest)
endif()

# Standalone cross-platform graphics driver factory test (free of Windows-only WWAudio)
add_executable(graphics_driver_test
    Core/GeneralsX/Drivers/D3D8FormatUtilsTest.cpp
    Core/GeneralsX/Drivers/D3D8FrontendTest.cpp
    Core/GeneralsX/Drivers/D3D8ShaderIRTest.cpp
    Core/GeneralsX/Drivers/D3D8VertexLayoutTest.cpp
    Core/GeneralsX/Drivers/D3D11DriverTest.cpp
    Core/GeneralsX/Drivers/GpuSelectionTest.cpp
    Core/GeneralsX/Drivers/GraphicsDriverFactoryTest.cpp
    Core/GeneralsX/Drivers/MetalDriverTest.cpp
    Core/GeneralsX/Drivers/OpenGLDriverTest.cpp
    Core/GeneralsX/Drivers/VulkanDriverTest.cpp
    Core/GeneralsX/Drivers/WebGLDriverTest.cpp
    $<$<NOT:$<BOOL:${SAGE_GFX_WEBGL2}>>:${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/WebGL/Source/WebGLShaders.cpp>
)
set_property(TARGET graphics_driver_test PROPERTY CXX_STANDARD 20)
target_include_directories(graphics_driver_test PRIVATE
    ${CMAKE_SOURCE_DIR}/Core/Libraries/Source/WWVegas/WWLib
    $<$<BOOL:${SAGE_GFX_D3D11}>:${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/D3D11/Include>
    $<$<BOOL:${SAGE_GFX_METAL}>:${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/Metal/Include>
    $<$<BOOL:${SAGE_GFX_OPENGL}>:${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/OpenGL/Include>
    $<$<BOOL:${SAGE_GFX_VULKAN}>:${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/Vulkan/Include>
    ${CMAKE_SOURCE_DIR}/Core/GeneralsX/Drivers/Graphics/WebGL/Include
)
target_link_libraries(graphics_driver_test PRIVATE
    core_config
    corei_graphics_driver_public
    core_gfx_d3d8_frontend
    d3d8_headers
    GTest::gtest
    GTest::gtest_main
)
rts_discover_tests(graphics_driver_test)
