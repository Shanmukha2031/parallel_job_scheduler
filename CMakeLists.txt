cmake_minimum_required(VERSION 3.10)
project(ParallelJobScheduler VERSION 1.0.0 LANGUAGES CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set build type to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler-specific options
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-g -O0 -DDEBUG)
    else()
        add_compile_options(-O3 -DNDEBUG)
    endif()
endif()

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Source files
set(SOURCES
    src/job.cpp
    src/resource_manager.cpp
    src/scheduler.cpp
    src/metrics.cpp
    src/cli.cpp
    src/main.cpp
)

# Create the main executable
add_executable(scheduler ${SOURCES})

# Link libraries
find_package(Threads REQUIRED)
target_link_libraries(scheduler Threads::Threads)

# Platform-specific libraries
if(APPLE)
    target_link_libraries(scheduler "-framework CoreFoundation")
endif()

# Create a library for testing
add_library(scheduler_lib STATIC ${SOURCES})
target_link_libraries(scheduler_lib Threads::Threads)

# Optional: Add Google Test for unit testing
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    
    # Find Google Test
    find_package(GTest QUIET)
    if(GTest_FOUND)
        # Create test executable
        add_executable(scheduler_tests
            test/test_job.cpp
            test/test_scheduler.cpp
            test/test_resource_manager.cpp
            test/test_metrics.cpp
        )
        
        target_link_libraries(scheduler_tests 
            scheduler_lib 
            GTest::GTest 
            GTest::Main
            Threads::Threads
        )
        
        # Add tests
        add_test(NAME JobTests COMMAND scheduler_tests --gtest_filter="JobTest.*")
        add_test(NAME SchedulerTests COMMAND scheduler_tests --gtest_filter="SchedulerTest.*")
        add_test(NAME ResourceManagerTests COMMAND scheduler_tests --gtest_filter="ResourceManagerTest.*")
        add_test(NAME MetricsTests COMMAND scheduler_tests --gtest_filter="MetricsTest.*")
        add_test(NAME AllTests COMMAND scheduler_tests)
        
        message(STATUS "Unit tests enabled. Build with: cmake --build . --target scheduler_tests")
    else()
        message(WARNING "Google Test not found. Unit tests will not be built.")
    endif()
endif()

# Installation
install(TARGETS scheduler DESTINATION bin)

# Create example executable
add_executable(example examples/example.cpp)
target_link_libraries(example scheduler_lib Threads::Threads)

# Documentation target (if Doxygen is available)
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in 
                   ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY)
    
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating API documentation with Doxygen"
        VERBATIM
    )
    
    message(STATUS "Documentation target available. Build with: cmake --build . --target docs")
endif()

# Print configuration summary
message(STATUS "")
message(STATUS "Configuration Summary:")
message(STATUS "  Project: ${PROJECT_NAME} v${PROJECT_VERSION}")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build tests: ${BUILD_TESTS}")
message(STATUS "  Install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "")
