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
        src/testBoundSpectrum.cpp
)

target_link_libraries(CoreLibTests
        PRIVATE
        CoreLib::CoreLib
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(CoreLibTests)

if(TARGET QuantumWellsWidgets)
    add_executable(QuantumWellsUiTests src/testUi.cpp)
    target_link_libraries(QuantumWellsUiTests PRIVATE QuantumWellsWidgets GTest::gtest)
    add_test(NAME QuantumWellsUiTests COMMAND QuantumWellsUiTests)
    set_tests_properties(QuantumWellsUiTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
