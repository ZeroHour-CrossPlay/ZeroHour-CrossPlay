# Contains options for VCPKG features

option(RTS_BUILD_OPTION_FFMPEG "Enable FFmpeg support" OFF)
if(RTS_BUILD_OPTION_FFMPEG)
    list(APPEND VCPKG_MANIFEST_FEATURES "ffmpeg")
endif()

# Windows games load the OS icu.dll at runtime. Only the unit tests link ICU from vcpkg.
option(RTS_TESTS_COMPARE_ICU "Build ICU from vcpkg for the tests that compare it with IcuLoader" ON)
if(RTS_BUILD_OPTION_TESTS AND RTS_TESTS_COMPARE_ICU)
    list(APPEND VCPKG_MANIFEST_FEATURES "tests")
endif()
