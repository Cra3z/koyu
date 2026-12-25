cmake_minimum_required(VERSION 3.26)

project(koyu
    VERSION 0.1.0
    DESCRIPTION "Modern C++23 Windows UI Automation and GUI control library for Computer Use agents"
    LANGUAGES CXX
)

if(NOT WIN32)
    message(FATAL_ERROR "koyu targets Windows (Windows 10 2004+ / Windows 11) exclusively.")
endif()

option(KOYU_BUILD_TESTS "Build Catch2 C++ tests" ON)
option(KOYU_BUILD_PYTHON "Build pybind11 Python bindings (koyu._core)" ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(ClangTools)

# Core dependencies from vcpkg
find_package(beman.execution CONFIG REQUIRED)
find_package(wil CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

set(KOYU_PUBLIC_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/koyu.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/error.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/geometry.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/monitor.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/clipboard.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/window.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/execution.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/when_any.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/types.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/element.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/patterns.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/snapshot.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/input.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/context.hpp"
)

set(KOYU_DETAIL_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/utf8.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/com_helpers.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/context_state.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/element_state.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/classic_uia_engine.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/remote_bytecode.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/koyu/detail/remote_ops_engine.hpp"
)

set(KOYU_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/version.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/error.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/geometry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/monitor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/clipboard.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/window.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/execution.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/classic_uia_engine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/remote_bytecode.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/remote_ops_engine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/element.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/patterns.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/snapshot.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/input.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/context.cpp"
)

add_library(koyu_core STATIC
    ${KOYU_PUBLIC_HEADERS}
    ${KOYU_DETAIL_HEADERS}
    ${KOYU_CORE_SOURCES}
)
add_library(koyu::core ALIAS koyu_core)

koyu_apply_compiler_options(koyu_core)

target_include_directories(koyu_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(koyu_core
    PUBLIC
        beman::execution
        nlohmann_json::nlohmann_json
    PRIVATE
        WIL::WIL
        ole32
        oleaut32
        uiautomationcore
        user32
        shcore
        runtimeobject
        psapi
)

set(KOYU_ALL_SOURCES ${KOYU_CORE_SOURCES})
set(KOYU_ALL_HEADERS ${KOYU_PUBLIC_HEADERS} ${KOYU_DETAIL_HEADERS})

if(KOYU_BUILD_PYTHON)
    if(NOT DEFINED Python_EXECUTABLE AND NOT DEFINED Python3_EXECUTABLE)
        find_program(_koyu_host_python NAMES python3 python NO_CMAKE_PATH NO_CMAKE_ENVIRONMENT_PATH)
        if(_koyu_host_python)
            set(Python_EXECUTABLE "${_koyu_host_python}" CACHE FILEPATH "Host Python executable")
            set(Python3_EXECUTABLE "${_koyu_host_python}" CACHE FILEPATH "Host Python3 executable")
        endif()
    endif()
    set(PYBIND11_FINDPYTHON ON)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter Development.Module)
    find_package(pybind11 CONFIG REQUIRED)

    set(KOYU_PYTHON_HEADERS
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/bindings.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/async_bridge.hpp"
    )

    set(KOYU_PYTHON_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/async_bridge.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/module.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/bind_types.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/bind_desktop.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/bind_patterns.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/bind_uia.cpp"
    )

    pybind11_add_module(_core MODULE
        ${KOYU_PYTHON_HEADERS}
        ${KOYU_PYTHON_SOURCES}
    )
    koyu_apply_compiler_options(_core)
    target_include_directories(_core PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/bindings")
    target_link_libraries(_core PRIVATE koyu::core)

    set_target_properties(_core PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python/koyu"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/python/koyu"
    )

    add_custom_command(TARGET _core POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/python/koyu"
            "${CMAKE_CURRENT_BINARY_DIR}/python/koyu"
        COMMENT "Staging Python koyu package alongside compiled _core module"
    )

    if(DEFINED SKBUILD_PROJECT_NAME)
        install(TARGETS _core LIBRARY DESTINATION koyu)
    endif()

    list(APPEND KOYU_ALL_HEADERS ${KOYU_PYTHON_HEADERS})
    list(APPEND KOYU_ALL_SOURCES ${KOYU_PYTHON_SOURCES})
endif()

if(KOYU_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 3 CONFIG REQUIRED)

    set(KOYU_TEST_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_smoke.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_error.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_utf8_geometry.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_desktop.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_execution.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_uia_core.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_patterns.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_remote_ops_and_snapshot.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/test_input_and_window.cpp"
    )

    add_executable(koyu_tests ${KOYU_TEST_SOURCES})
    koyu_apply_compiler_options(koyu_tests)
    target_link_libraries(koyu_tests
        PRIVATE
            koyu::core
            WIL::WIL
            Catch2::Catch2WithMain
            comctl32
    )

    add_executable(koyu_test_fixture "${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/fixture_main.cpp")
    koyu_apply_compiler_options(koyu_test_fixture)
    target_link_libraries(koyu_test_fixture PRIVATE user32 gdi32 comctl32)

    include(Catch)
    catch_discover_tests(koyu_tests)
endif()

koyu_register_clang_tools(
    HEADERS ${KOYU_ALL_HEADERS}
    SOURCES ${KOYU_ALL_SOURCES}
)
