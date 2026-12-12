# На macOS Homebrew ставит Qt6 в /opt/homebrew (Apple Silicon) или /usr/local (Intel)
if (APPLE AND NOT VCPKG_MANIFEST_MODE)
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew" "/usr/local")
endif ()

find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport)

# --- QCustomPlot: библиотека графиков (qcustomplot.h + qcustomplot.cpp, без собственного CMakeLists) ---
include(FetchContent)
FetchContent_Declare(
        qcustomplot
        URL https://www.qcustomplot.com/release/2.1.1/QCustomPlot-source.tar.gz
        URL_HASH SHA256=5e2d22dec779db8f01f357cbdb25e54fbcf971adaee75eae8d7ad2444487182f
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(qcustomplot)

add_library(QCustomPlot STATIC
        ${qcustomplot_SOURCE_DIR}/qcustomplot.cpp
        ${qcustomplot_SOURCE_DIR}/qcustomplot.h
)

target_include_directories(QCustomPlot SYSTEM PUBLIC ${qcustomplot_SOURCE_DIR})
if(MSVC)
    target_compile_options(QCustomPlot PRIVATE /wd4996)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    target_compile_options(QCustomPlot PRIVATE -Wno-deprecated-declarations)
endif()
target_link_libraries(QCustomPlot PUBLIC Qt6::Widgets Qt6::PrintSupport)
set_target_properties(QCustomPlot PROPERTIES AUTOMOC ON)


add_library(QuantumWellsWidgets STATIC
        src/MainWindow.cpp
        src/MainWindow.hpp
        src/ParametersPanel.cpp
        src/ParametersPanel.hpp
        src/WellPlot.cpp
        src/WellPlot.hpp
        src/LevelsTable.cpp
        src/LevelsTable.hpp
        src/SystemDescriptor.hpp
        src/SingleWellDescriptor.cpp
        src/SingleWellDescriptor.hpp
        src/DoubleWellDescriptor.cpp
        src/DoubleWellDescriptor.hpp
        src/SolvedProblem.hpp
        src/SystemRegistry.cpp
        src/SystemRegistry.hpp
        src/PlotSampling.hpp
        src/PlotData.cpp
        src/PlotData.hpp
        src/UnitLabels.hpp
        src/UiConfig.hpp
)
set_target_properties(QuantumWellsWidgets PROPERTIES AUTOMOC ON)

target_include_directories(QuantumWellsWidgets PUBLIC src)
target_link_libraries(QuantumWellsWidgets
        PUBLIC
        CoreLib::CoreLib
        QCustomPlot
        Qt6::Widgets
)

qt_add_executable(QuantumWellsUI WIN32 src/main.cpp)
target_link_libraries(QuantumWellsUI PRIVATE QuantumWellsWidgets)
