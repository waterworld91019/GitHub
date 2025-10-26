# =============================================================================
# SCEMI Dynamic Pipes - CMake Configuration
# =============================================================================
# This CMake file provides a cross-platform build system for the SCEMI
# Dynamic Pipes implementation.
#
# Usage:
#   mkdir build && cd build
#   cmake ..
#   make
# =============================================================================

cmake_minimum_required(VERSION 3.10)
project(SCEMI_Dynamic_Pipes VERSION 1.0.0 LANGUAGES CXX)

# -----------------------------------------------------------------------------
# Project Configuration
# -----------------------------------------------------------------------------

# Set C++ standard
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER}")

# -----------------------------------------------------------------------------
# Options
# -----------------------------------------------------------------------------

option(BUILD_SHARED_LIBS "Build shared libraries" ON)
option(BUILD_EXAMPLES "Build example programs" ON)
option(BUILD_TESTS "Build test programs" ON)
option(ENABLE_THREADS "Enable threading support" ON)

# -----------------------------------------------------------------------------
# Find Dependencies
# -----------------------------------------------------------------------------

# Thread library (required for C++11 threading)
if(ENABLE_THREADS)
    set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
    set(THREADS_PREFER_PTHREAD_FLAG TRUE)
    find_package(Threads REQUIRED)
endif()

# -----------------------------------------------------------------------------
# Compiler Flags
# -----------------------------------------------------------------------------

# Common flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# Debug flags
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0 -DDEBUG")

# Release flags
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")

# Position Independent Code (required for shared libraries)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# -----------------------------------------------------------------------------
# Include Directories
# -----------------------------------------------------------------------------

include_directories(
    ${PROJECT_SOURCE_DIR}/src/include
)

# -----------------------------------------------------------------------------
# Source Files
# -----------------------------------------------------------------------------

set(SCEMI_DPI_SOURCES
    src/dpi/scemi_pipe_manager.cpp
)

set(SCEMI_DPI_HEADERS
    src/include/scemi_dpi.h
    src/include/scemi_types.h
)

# -----------------------------------------------------------------------------
# SCEMI DPI Library
# -----------------------------------------------------------------------------

add_library(scemi_dpi ${SCEMI_DPI_SOURCES})

target_include_directories(scemi_dpi
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/include>
        $<INSTALL_INTERFACE:include>
)

if(ENABLE_THREADS)
    target_link_libraries(scemi_dpi PRIVATE Threads::Threads)
endif()

# Set library properties
set_target_properties(scemi_dpi PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
    PUBLIC_HEADER "${SCEMI_DPI_HEADERS}"
)

# -----------------------------------------------------------------------------
# Examples
# -----------------------------------------------------------------------------

if(BUILD_EXAMPLES)
    # C++ standalone test
    add_executable(scemi_test_cpp
        examples/scemi_test_c.cpp
    )
    target_link_libraries(scemi_test_cpp PRIVATE scemi_dpi)

    if(ENABLE_THREADS)
        target_link_libraries(scemi_test_cpp PRIVATE Threads::Threads)
    endif()
endif()

# -----------------------------------------------------------------------------
# Installation
# -----------------------------------------------------------------------------

include(GNUInstallDirs)

# Install library
install(TARGETS scemi_dpi
    EXPORT SCEMITargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/scemi
)

# Install examples (optional)
if(BUILD_EXAMPLES)
    install(TARGETS scemi_test_cpp
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

# Install SystemVerilog files
install(DIRECTORY rtl/scemi/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/scemi/rtl
    FILES_MATCHING PATTERN "*.sv" PATTERN "*.svh"
)

# Install documentation
install(FILES
    README.md
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
)

install(DIRECTORY docs/
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
    FILES_MATCHING PATTERN "*.md"
)

# -----------------------------------------------------------------------------
# Export Configuration
# -----------------------------------------------------------------------------

# Export targets for use in other CMake projects
install(EXPORT SCEMITargets
    FILE SCEMITargets.cmake
    NAMESPACE SCEMI::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SCEMI
)

# Create config file
include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/SCEMIConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/SCEMIConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SCEMI
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/SCEMIConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/SCEMIConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/SCEMIConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SCEMI
)

# -----------------------------------------------------------------------------
# Package Configuration (CPack)
# -----------------------------------------------------------------------------

set(CPACK_PACKAGE_NAME "SCEMI-Dynamic-Pipes")
set(CPACK_PACKAGE_VENDOR "SCEMI Implementation")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "SCEMI 2.4 Dynamic Pipes with DPI")
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")

include(CPack)

# -----------------------------------------------------------------------------
# Summary
# -----------------------------------------------------------------------------

message(STATUS "")
message(STATUS "SCEMI Dynamic Pipes Configuration Summary")
message(STATUS "==========================================")
message(STATUS "Version:           ${PROJECT_VERSION}")
message(STATUS "Build type:        ${CMAKE_BUILD_TYPE}")
message(STATUS "Shared libraries:  ${BUILD_SHARED_LIBS}")
message(STATUS "Build examples:    ${BUILD_EXAMPLES}")
message(STATUS "Threading:         ${ENABLE_THREADS}")
message(STATUS "Install prefix:    ${CMAKE_INSTALL_PREFIX}")
message(STATUS "")
