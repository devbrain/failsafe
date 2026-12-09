cmake_minimum_required(VERSION 3.20)

project(failsafe
    VERSION 1.1.0
    DESCRIPTION "A header-only C++ error handling library"
    LANGUAGES CXX
)

# =============================================================================
# Neutrino CMake Integration
# =============================================================================

include(FetchContent)

if(NOT DEFINED NEUTRINO_CMAKE_DIR)
    FetchContent_Declare(neutrino_cmake
        GIT_REPOSITORY https://github.com/devbrain/neutrino-cmake.git
        GIT_TAG master
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(neutrino_cmake)
    set(NEUTRINO_CMAKE_DIR "${neutrino_cmake_SOURCE_DIR}/cmake")
endif()

list(APPEND CMAKE_MODULE_PATH "${NEUTRINO_CMAKE_DIR}")
include(NeutrinoInit)

# =============================================================================
# Options
# =============================================================================

neutrino_define_options(failsafe)

option(NEUTRINO_FAILSAFE_BUILD_DOCS
    "Build documentation with Doxygen"
    OFF
)

option(NEUTRINO_FAILSAFE_USE_CPPTRACE
    "Enrich exceptions with cpptrace stack traces"
    OFF
)

option(NEUTRINO_FAILSAFE_USE_MAGIC_ENUM
    "Format enum values by name using magic_enum"
    OFF
)

# =============================================================================
# Dependencies
# =============================================================================

include(${NEUTRINO_CMAKE_DIR}/deps/termcolor.cmake)
include(${NEUTRINO_CMAKE_DIR}/deps/utf8cpp.cmake)
include(${NEUTRINO_CMAKE_DIR}/deps/expected.cmake)

neutrino_fetch_termcolor()
neutrino_fetch_utf8cpp()
neutrino_fetch_expected()

if(NEUTRINO_FAILSAFE_USE_CPPTRACE)
    include(${NEUTRINO_CMAKE_DIR}/deps/cpptrace.cmake)
    neutrino_fetch_cpptrace()
endif()

if(NEUTRINO_FAILSAFE_USE_MAGIC_ENUM)
    include(${NEUTRINO_CMAKE_DIR}/deps/magic_enum.cmake)
    neutrino_fetch_magic_enum()
endif()

# =============================================================================
# Library Target
# =============================================================================

add_library(failsafe INTERFACE)
add_library(neutrino::failsafe ALIAS failsafe)

target_include_directories(failsafe INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(failsafe INTERFACE
    termcolor::termcolor
    utf8cpp::utf8cpp
    tl::expected
)

if(NEUTRINO_FAILSAFE_USE_CPPTRACE)
    target_link_libraries(failsafe INTERFACE cpptrace::cpptrace)
    target_compile_definitions(failsafe INTERFACE FAILSAFE_USE_CPPTRACE=1)
endif()

if(NEUTRINO_FAILSAFE_USE_MAGIC_ENUM)
    target_link_libraries(failsafe INTERFACE magic_enum::magic_enum)
    target_compile_definitions(failsafe INTERFACE FAILSAFE_USE_MAGIC_ENUM=1)
endif()

target_compile_definitions(failsafe INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>
)

target_compile_features(failsafe INTERFACE cxx_std_17)

# =============================================================================
# Tests
# =============================================================================

if(NEUTRINO_FAILSAFE_BUILD_TESTS)
    include(${NEUTRINO_CMAKE_DIR}/deps/doctest.cmake)
    neutrino_fetch_doctest()

    enable_testing()
    add_subdirectory(test)
endif()

# =============================================================================
# Examples
# =============================================================================

if(NEUTRINO_FAILSAFE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# =============================================================================
# Documentation
# =============================================================================

if(NEUTRINO_FAILSAFE_BUILD_DOCS)
    find_package(Doxygen QUIET COMPONENTS dot)
    if(DOXYGEN_FOUND)
        message(STATUS "Doxygen found: ${DOXYGEN_EXECUTABLE}")
        if(DOXYGEN_DOT_FOUND)
            message(STATUS "Graphviz dot found: ${DOXYGEN_DOT_EXECUTABLE}")
            set(DOXYGEN_DOT_PATH ${DOXYGEN_DOT_EXECUTABLE})
        else()
            message(STATUS "Graphviz dot not found. Graphs will not be generated.")
            set(DOXYGEN_DOT_PATH "")
        endif()

        # Configure Doxyfile from template
        set(DOXYFILE_IN ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in)
        set(DOXYFILE_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)
        configure_file(${DOXYFILE_IN} ${DOXYFILE_OUT} @ONLY)

        # Create docs directory
        set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/docs)
        file(MAKE_DIRECTORY ${DOXYGEN_OUT})

        # Find all header files for dependencies
        file(GLOB_RECURSE FAILSAFE_HEADERS
            ${CMAKE_CURRENT_SOURCE_DIR}/include/failsafe/*.hh
            ${CMAKE_CURRENT_SOURCE_DIR}/include/failsafe/*.h
        )

        # Add custom targets for documentation
        add_custom_target(docs
            COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYFILE_OUT}
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
            COMMENT "Generating API documentation with Doxygen"
            DEPENDS ${FAILSAFE_HEADERS} ${DOXYFILE_OUT}
            VERBATIM
        )

        add_custom_target(docs-view
            COMMAND ${CMAKE_COMMAND} -E echo "Opening documentation in default browser..."
            COMMAND xdg-open ${DOXYGEN_OUT}/html/index.html || open ${DOXYGEN_OUT}/html/index.html || start ${DOXYGEN_OUT}/html/index.html
            DEPENDS docs
            COMMENT "Opening documentation in browser"
            VERBATIM
        )

        message(STATUS "Documentation will be built in: ${DOXYGEN_OUT}")
        message(STATUS "Use 'make docs' to build documentation")
        message(STATUS "Use 'make docs-view' to build and open documentation")
    else()
        message(WARNING "Doxygen not found. Documentation will not be built.")
    endif()
endif()

# =============================================================================
# Installation
# =============================================================================

if(NEUTRINO_FAILSAFE_INSTALL)
    include(NeutrinoInstall)

    neutrino_install_headers(failsafe)

    set(_failsafe_export_deps "")
    if(TARGET termcolor::termcolor)
        get_target_property(_termcolor_target termcolor::termcolor ALIASED_TARGET)
        if(NOT _termcolor_target)
            set(_termcolor_target termcolor::termcolor)
        endif()
        list(APPEND _failsafe_export_deps "${_termcolor_target}")
    endif()
    if(TARGET utf8cpp::utf8cpp)
        get_target_property(_utf8cpp_target utf8cpp::utf8cpp ALIASED_TARGET)
        if(NOT _utf8cpp_target)
            set(_utf8cpp_target utf8cpp::utf8cpp)
        endif()
        list(APPEND _failsafe_export_deps "${_utf8cpp_target}")
    endif()
    if(TARGET tl::expected)
        get_target_property(_expected_target tl::expected ALIASED_TARGET)
        if(NOT _expected_target)
            set(_expected_target tl::expected)
        endif()
        list(APPEND _failsafe_export_deps "${_expected_target}")
    endif()
    if(NEUTRINO_FAILSAFE_USE_CPPTRACE AND TARGET cpptrace::cpptrace)
        get_target_property(_cpptrace_target cpptrace::cpptrace ALIASED_TARGET)
        if(NOT _cpptrace_target)
            set(_cpptrace_target cpptrace::cpptrace)
        endif()
        list(APPEND _failsafe_export_deps "${_cpptrace_target}")
    endif()
    if(_failsafe_export_deps)
        install(TARGETS ${_failsafe_export_deps} EXPORT failsafeTargets)
    endif()

    # termcolor and tl::expected are header-only and have no package of their own:
    # neutrino-cmake fetched their headers and declared their targets in this build,
    # so failsafe installs their headers with the targets it exports.
    FetchContent_GetProperties(termcolor)
    FetchContent_GetProperties(expected)
    if(NOT termcolor_POPULATED OR NOT expected_POPULATED)
        message(FATAL_ERROR "failsafe installs termcolor's and tl::expected's headers: "
            "they must come from neutrino-cmake's deps/termcolor.cmake and deps/expected.cmake")
    endif()
    install(DIRECTORY "${termcolor_SOURCE_DIR}/termcolor"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(DIRECTORY "${expected_SOURCE_DIR}/include/tl"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

    # termcolor, utf8cpp and tl::expected are in failsafeTargets: no find_dependency for them.
    set(_failsafe_install_deps "")
    if(NEUTRINO_FAILSAFE_USE_CPPTRACE)
        list(APPEND _failsafe_install_deps "find_dependency(cpptrace REQUIRED)")
    endif()
    if(NEUTRINO_FAILSAFE_USE_MAGIC_ENUM)
        list(APPEND _failsafe_install_deps "find_dependency(magic_enum CONFIG REQUIRED)")
    endif()

    neutrino_install_library(failsafe
        NAMESPACE neutrino::
        COMPATIBILITY SameMajorVersion
        DEPENDENCIES ${_failsafe_install_deps}
    )

    # Install documentation if built
    if(NEUTRINO_FAILSAFE_BUILD_DOCS AND DOXYGEN_FOUND)
        install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/docs/html
            DESTINATION share/doc/failsafe
            OPTIONAL
        )
    endif()
endif()

# =============================================================================
# Summary
# =============================================================================

neutrino_is_top_level(_failsafe_is_top_level)
if(_failsafe_is_top_level)
    neutrino_print_options(failsafe)
endif()
