# Unit tests of a library, from repo-templates : change this file in repo-templates, not here.
#
#   tests/generic/test_<name>.cpp   hardware independent : on the host (with coverage), and on any board
#   tests/<family>/test_<name>.cpp  need the MCU family, eg. tests/efx32s2/ : on any board of that family
#   tests/<board>/test_<name>.cpp   need the hardware of one board, eg. tests/k4e345/ : only on that board
#   tests/compile_fail/<name>.cpp   must be rejected by the compiler (static_assert) : host only
#   tests/fakes/                    stand-ins for vendor headers and backends, on the include path of every test
#   tests/tests.cmake               optional : what is specific to this library, included at the end
#
# Every test file is its own Unity executable with its own main(), registered with ctest. Adding a test file needs no
# change here. Test file names must be unique over all folders.
#
# The library can set, in its CMakeLists.txt before add_subdirectory(tests) :
#   TESTS_LINK_LIBRARIES         what every test links, default : the library itself
#   TESTS_TARGET_LINK_LIBRARIES  what the family and board tests link on top of that, eg. board_nvm3
#
# Host : ./scripts/test.sh. Board : ./scripts/test-target.sh <board>, see tests/target.cmake.

include(FetchContent)
FetchContent_Declare(unity SOURCE_DIR $ENV{UNITY_DIR})
FetchContent_MakeAvailable(unity)

if(NOT DEFINED TESTS_LINK_LIBRARIES)
    set(TESTS_LINK_LIBRARIES ${PROJECT_NAME})
endif()

# What every test image has, on the host and on a board
function(tests_configure test_target)
    target_compile_definitions(${test_target} PRIVATE generic unitTesting)
    # The language rules of the firmware (strategy 5.1), also on the host : a throw, dynamic_cast or typeid fails here
    target_compile_options(${test_target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
    target_include_directories(${test_target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/fakes)
endfunction()

file(GLOB generic_test_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/generic/test_*.cpp)

# ---------------------------------------------------------------------------
# On a board : one test image per test file, built with the board's production flags and run on the board by ctest
# through a J-Link GDB server (see the boards readme, "Unit tests on the board"). No coverage.
# ---------------------------------------------------------------------------
if(CMAKE_CROSSCOMPILING)
    enable_language(C ASM)        # the board's startup code and SDK sources
    set(BOARDS_BUILD_TESTS OFF CACHE BOOL "" FORCE)        # no hello-<board> here
    add_subdirectory(${boards_SOURCE_DIR} ${CMAKE_BINARY_DIR}/boards)
    board_unittest_configure_unity(unity)

    if(DEFINED PLATFORM_FAMILY)
        set(tests_family ${PLATFORM_FAMILY})
    else()
        get_filename_component(tests_family ${FAMILY_DIR} NAME)        # the family of the board, eg. efx32s2
    endif()

    # Generic tests : only the startup code of the board, no vendor initialization
    foreach(test_source IN LISTS generic_test_sources)
        get_filename_component(test_name ${test_source} NAME_WE)
        board_add_unittest(${test_name}-${BOARD} ${test_source} LINK_LIBRARIES ${TESTS_LINK_LIBRARIES} unity STARTUP_ONLY)
        tests_configure(${test_name}-${BOARD})
    endforeach()

    # Family and board tests : the full board (vendor initialization, drivers), whose drivers need the buffers library
    file(GLOB hardware_test_sources CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/${tests_family}/test_*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/${BOARD}/test_*.cpp)
    if(hardware_test_sources AND NOT TARGET buffers)
        # At its latest release, unless the library pins it (BUFFERS_TAG) or uses a local copy, see target.cmake
        set(tests_buffers_repository https://github.com/Strooom/buffers.git)
        if(NOT BUFFERS_TAG AND NOT FETCHCONTENT_SOURCE_DIR_BUFFERS)
            tests_latest_release(BUFFERS_TAG ${tests_buffers_repository})
        endif()
        message(STATUS "buffers : ${BUFFERS_TAG}${FETCHCONTENT_SOURCE_DIR_BUFFERS}")
        FetchContent_Declare(buffers
            GIT_REPOSITORY ${tests_buffers_repository}
            GIT_TAG        ${BUFFERS_TAG}
        )
        FetchContent_MakeAvailable(buffers)
    endif()
    foreach(test_source IN LISTS hardware_test_sources)
        get_filename_component(test_name ${test_source} NAME_WE)
        board_add_unittest(${test_name}-${BOARD} ${test_source} LINK_LIBRARIES ${TESTS_LINK_LIBRARIES} ${TESTS_TARGET_LINK_LIBRARIES} unity)
        tests_configure(${test_name}-${BOARD})
    endforeach()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests.cmake)
        include(${CMAKE_CURRENT_SOURCE_DIR}/tests.cmake)
    endif()
    return()
endif()

# ---------------------------------------------------------------------------
# On the host : generic tests with coverage, and the compile-fail tests
# ---------------------------------------------------------------------------
foreach(test_source IN LISTS generic_test_sources)
    get_filename_component(test_target ${test_source} NAME_WE)
    add_executable(${test_target} ${test_source})
    tests_configure(${test_target})
    target_link_libraries(${test_target} PRIVATE ${TESTS_LINK_LIBRARIES} unity)
    # Coverage instrumentation : the .gcno / .gcda files gcovr reads in scripts/test.sh. A header-only library is only
    # compiled here, in the test executables. gcovr merges the data of all of them into one report.
    # -fkeep-inline-functions : an inline function no test calls is still compiled, so it counts as not covered instead
    # of being invisible to the coverage report.
    target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror --coverage -fkeep-inline-functions -O0 -g)
    target_link_options(${test_target} PRIVATE --coverage)
    add_test(NAME ${test_target} COMMAND ${test_target})
endforeach()

# A library with .cpp sources of its own (STATIC, OBJECT) is compiled with coverage too
foreach(library IN LISTS TESTS_LINK_LIBRARIES)
    if(TARGET ${library})
        get_target_property(library_type ${library} TYPE)
        get_target_property(library_dir ${library} SOURCE_DIR)
        if(NOT library_type STREQUAL "INTERFACE_LIBRARY" AND library_dir STREQUAL PROJECT_SOURCE_DIR)
            target_compile_options(${library} PRIVATE --coverage -O0 -g $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
        endif()
    endif()
endforeach()

# Compile-fail tests : the ctest passes when the build fails. Excluded from the default build, only compiled when
# ctest runs them.
file(GLOB compile_fail_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/*.cpp)
foreach(compile_fail_source IN LISTS compile_fail_sources)
    get_filename_component(compile_fail_name ${compile_fail_source} NAME_WE)
    set(test_target compile_fail_${compile_fail_name})
    add_library(${test_target} OBJECT ${compile_fail_source})
    target_link_libraries(${test_target} PRIVATE ${TESTS_LINK_LIBRARIES})
    set_target_properties(${test_target} PROPERTIES EXCLUDE_FROM_ALL TRUE EXCLUDE_FROM_DEFAULT_BUILD TRUE)
    add_test(NAME ${test_target} COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${test_target})
    set_tests_properties(${test_target} PROPERTIES WILL_FAIL TRUE)
endforeach()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/tests.cmake)
endif()
