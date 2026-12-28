# Fetch Google Test for the unit test executables.
# It is always built from source, so that it uses the same compiler, architecture and runtime library as the game.

set(BUILD_GMOCK OFF)

FetchContent_Declare(
    googletest
    EXCLUDE_FROM_ALL # Exclude Google Test's development files from the INSTALL target.
    GIT_REPOSITORY https://github.com/TheSuperHackers/google-test
    GIT_TAG        063de7e9578f82b369302001269680b4b1553359 # 1.18.0
)

# The game replaces operator new, so memory must not cross into a DLL. SDL3_image turns BUILD_SHARED_LIBS on in the cache.
set(_googletest_shared_libs ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(googletest)
set(BUILD_SHARED_LIBS ${_googletest_shared_libs})
unset(_googletest_shared_libs)
