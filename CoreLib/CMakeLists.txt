
add_library(CoreLib STATIC
        src/AnalyticWellSolver.cpp
        src/BoundSpectrum.hpp
        src/DoubleWellParameters.cpp
        src/PiecewiseWellSolver.cpp
        src/EqSolver.cpp
        src/QuantumProblem.cpp
        src/SingleWellSolver.cpp
        src/SingleWellSystem.cpp
        src/SpectrumSolver.cpp
        include/EnergyLevel.hpp
        include/DoubleWellParameters.hpp
        include/EqSolver.hpp
        include/IntegralCalculator.hpp
        include/QuantumProblem.hpp
        include/QuantumSystem.hpp
        include/RootBracketFinder.hpp
        include/RootSearchTypes.hpp
        include/SingleWellParameters.hpp
        include/SingleWellSolveOptions.hpp
        include/SingleWellSolver.hpp
        include/SingleWellSystem.hpp
        include/SolveOptions.hpp
        include/SpectrumResult.hpp
        include/SpectrumSolver.hpp
        include/Tools.hpp
        src/Entity/Segment.cpp
        include/Entity/Segment.hpp
        src/Entity/PotentialProfile.cpp
        include/Entity/PotentialProfile.hpp)

add_library(CoreLib::CoreLib ALIAS CoreLib)

target_include_directories(CoreLib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
