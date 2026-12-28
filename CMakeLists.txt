# SPDX-FileCopyrightText: 2026 Sigmastone OÜ
# SPDX-License-Identifier: MIT-0

# A Neurotrader algorithm plugin in C++.
#
# The plugin is a library at the top of the build folder. The tests are a program of their own, in
# a build folder of their own, because they are compiled with AddressSanitizer:
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#
#   cmake -S . -B build-tests -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPROJECT_TESTS=ON
#   cmake --build build-tests --config RelWithDebInfo
#   ctest --test-dir build-tests -C RelWithDebInfo --output-on-failure

cmake_minimum_required(VERSION 3.22)
# The name of the project is the name Neurotrader files the plugin under. Give your plugin a name
# of its own.
project(neurotrader-plugin-skeleton LANGUAGES CXX)

option(PROJECT_TESTS "Build the tests in place of the plugin" OFF)
set(NEUROTRADER_SDK_DIR "" CACHE PATH
    "The sources of the Neurotrader SDK for C++, to build with them in place of the ones below")

# AddressSanitizer reports a read or a write outside the memory of an object, which C++ itself
# does not notice. The whole program has to be compiled with it, the SDK included, or it reports
# what is no error.
if(PROJECT_TESTS)
  if(MSVC)
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
  endif()
endif()

# The SDK is compiled together with the plugin, by the same compiler and with the same settings,
# so there is no binary of the SDK to match. CMake downloads the sources of one release and
# compares them with the checksum. To move to another release, change both lines to the ones that
# its page states: https://github.com/sigmastone-io/neurotrader-sdk-cpp/releases
if(NEUROTRADER_SDK_DIR)
  add_subdirectory("${NEUROTRADER_SDK_DIR}" sdk)
else()
  # A file of the SDK is as old as its download, so that another version is compiled again.
  if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
  endif()
  include(FetchContent)
  FetchContent_Declare(
    neurotrader_sdk
    URL https://github.com/sigmastone-io/neurotrader-sdk-cpp/releases/download/v0.1.0-beta.6/neurotrader-sdk-cpp-0.1.0-beta.6.tar.gz
    URL_HASH SHA256=574631b0830830863da4e167a4f82439557bb4e3fe07046b81d2ad9a66a0de3f)
  FetchContent_MakeAvailable(neurotrader_sdk)
endif()

function(project_warnings target)
  neurotrader_sdk_warnings(${target})
  if(MSVC)
    # A class with a Decimal beside a smaller member is padded, which is no fault.
    target_compile_options(${target} PRIVATE /wd4324)
  endif()
endfunction()

if(NOT PROJECT_TESTS)
  # Makes the library with the settings a plugin needs: the C++ runtime inside it, nothing visible
  # but the functions Neurotrader calls, and the same arithmetic on every processor.
  neurotrader_add_plugin(${PROJECT_NAME} src/plugin.cpp)
  project_warnings(${PROJECT_NAME})
  return()
endif()

# The tests use doctest, as its one header, held to a checksum.
set(doctest ${CMAKE_CURRENT_BINARY_DIR}/third_party/doctest/doctest.h)
if(NOT EXISTS ${doctest})
  file(
    DOWNLOAD https://github.com/doctest/doctest/releases/download/v2.4.12/doctest.h ${doctest}
    EXPECTED_HASH SHA256=2a31654ead2a6e5ef93086ca97659b701710c80275207b3bdb12676c012daceb
    TLS_VERIFY ON)
endif()

enable_testing()
neurotrader_add_program(algorithm_tests tests/test_algorithm.cpp)
target_include_directories(algorithm_tests PRIVATE src)
target_include_directories(algorithm_tests SYSTEM
                           PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/third_party/doctest)
target_compile_definitions(algorithm_tests PRIVATE DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN)
project_warnings(algorithm_tests)
add_test(NAME algorithm_tests COMMAND algorithm_tests)
