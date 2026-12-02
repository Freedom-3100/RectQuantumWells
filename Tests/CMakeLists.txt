if(VCPKG_MANIFEST_MODE)
    find_package(GTest CONFIG REQUIRED)
else()
    include(FetchContent)

    FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
    )

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(CoreLibTests
        src/testSolver.cpp
        src/testIntegral.cpp
        src/testBracketFinder.cpp
        src/testSingleWell.cpp
        src/testPotentialProfile.cpp
        src/testSpectrumSolver.cpp
)

target_link_libraries(CoreLibTests
        PRIVATE
        CoreLib::CoreLib
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(CoreLibTests)
