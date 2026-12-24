#  cppwheels static library CMakeLists.txt
#
#  Copyright (C) 2026, Martin Young <martin_young@live.cn>
#
#  SPDX-License-Identifier: MIT
#------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.15)

project(cppwheels
    VERSION 1.0.0
    LANGUAGES CXX
    DESCRIPTION "C++20 utility library (cppwheels)"
)

#----------------------------------------------------------------------
# Explicit source list. GLOB is intentionally avoided so that adding or
# removing a translation unit is a reviewed CMake change.
#----------------------------------------------------------------------
set(CPPWHEELS_SOURCES
    src/cfgfile.cpp
    src/httpurl.cpp
    src/ip4.cpp
    src/ltuuid.cpp
    src/mimenodes.cpp
    src/procext.cpp
    src/strext.cpp
)

#----------------------------------------------------------------------
# Generate the version header into the build tree.
#----------------------------------------------------------------------
set(CPPWHEELS_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.hpp.in"
    "${CPPWHEELS_GENERATED_DIR}/cppwheels/version.hpp"
    @ONLY
)

#----------------------------------------------------------------------
# Library target
#----------------------------------------------------------------------
add_library(cppwheels STATIC ${CPPWHEELS_SOURCES})
add_library(cppwheels::cppwheels ALIAS cppwheels)

target_compile_features(cppwheels PUBLIC cxx_std_20)

target_include_directories(cppwheels
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CPPWHEELS_GENERATED_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

#----------------------------------------------------------------------
# Compiler warnings
#----------------------------------------------------------------------
if(MSVC)
    target_compile_options(cppwheels PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(cppwheels PRIVATE -Wall -Wextra -Wpedantic)
endif()

#----------------------------------------------------------------------
# Install rules
#----------------------------------------------------------------------
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS cppwheels
    EXPORT cppwheelsTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/cppwheels"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.hpp"
)

install(FILES "${CPPWHEELS_GENERATED_DIR}/cppwheels/version.hpp"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cppwheels
)

#----------------------------------------------------------------------
# Package config files for find_package(cppwheels)
#----------------------------------------------------------------------
set(CPPWHEELS_CMAKE_CONFIG_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/cppwheels")

install(EXPORT cppwheelsTargets
    FILE cppwheelsTargets.cmake
    NAMESPACE cppwheels::
    DESTINATION ${CPPWHEELS_CMAKE_CONFIG_DIR}
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/cppwheelsConfig.cmake.in"
    "${CPPWHEELS_GENERATED_DIR}/cppwheelsConfig.cmake"
    INSTALL_DESTINATION ${CPPWHEELS_CMAKE_CONFIG_DIR}
)

write_basic_package_version_file(
    "${CPPWHEELS_GENERATED_DIR}/cppwheelsConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    "${CPPWHEELS_GENERATED_DIR}/cppwheelsConfig.cmake"
    "${CPPWHEELS_GENERATED_DIR}/cppwheelsConfigVersion.cmake"
    DESTINATION ${CPPWHEELS_CMAKE_CONFIG_DIR}
)
