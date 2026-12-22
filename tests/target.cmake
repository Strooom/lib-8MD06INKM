# Unit tests on a board, from repo-templates. Included by the library's CMakeLists.txt before project().
#
# Configured with -DBOARD=<board> (scripts/test-target.sh) and only when the library is the top-level project : finds
# the boards repository that has BOARD (boards-silabs, boards-st), at its latest release, and includes its boards.cmake,
# which selects the cross toolchain. Without BOARD, or when the library is a submodule of an application, it does
# nothing.
#
# The repositories are fetched in the order of tests_boards_repositories until one has the folder <BOARD>/ with a
# board.cmake; a repository without a release yet is skipped.
#
# The latest release is the default for every repository the tests fetch (boards, buffers). To pin one in the
# exceptional case, set it in the library's CMakeLists.txt before including this file, with the reason next to it, eg.
# set(BOARDS_SILABS_TAG v1.1) or set(BOARDS_ST_TAG v0.1). BOARDS_TAG, from before boards-st, still pins boards-silabs.
#
# To use a local checkout of the boards repository that has BOARD instead (offline, or no GitHub credentials in the
# container) :
#   -DFETCHCONTENT_SOURCE_DIR_BOARDS=<path to boards-silabs or boards-st>

# tests_latest_release(<variable> <repository> [OPTIONAL]) : the newest release tag (vX.Y or vX.Y.Z) of a git
# repository. Without a release tag : an error, or with OPTIONAL an empty <variable>.
function(tests_latest_release variable repository)
    find_package(Git REQUIRED QUIET)
    execute_process(COMMAND ${GIT_EXECUTABLE} ls-remote --tags --refs ${repository}
                    OUTPUT_VARIABLE refs RESULT_VARIABLE result ERROR_VARIABLE error)
    string(REGEX MATCHALL "refs/tags/v[0-9]+\\.[0-9]+(\\.[0-9]+)?\n" tags "${refs}")
    set(latest "")
    foreach(tag IN LISTS tags)
        string(REGEX REPLACE "refs/tags/v([0-9.]+)\n" "\\1" version "${tag}")
        if((latest STREQUAL "") OR (version VERSION_GREATER latest))
            set(latest ${version})
        endif()
    endforeach()
    if(latest STREQUAL "")
        if("OPTIONAL" IN_LIST ARGN)
            set(${variable} "" PARENT_SCOPE)
            return()
        endif()
        message(FATAL_ERROR "No release tag found in ${repository} : ${error}")
    endif()
    set(${variable} v${latest} PARENT_SCOPE)
endfunction()

if(BOARD AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(FetchContent)
    set(tests_boards_repositories boards-silabs boards-st)
    if(BOARDS_TAG AND NOT BOARDS_SILABS_TAG)
        message(STATUS "BOARDS_TAG pins boards-silabs : rename it to BOARDS_SILABS_TAG")
        set(BOARDS_SILABS_TAG ${BOARDS_TAG})
    endif()

    set(boards_SOURCE_DIR "")
    if(FETCHCONTENT_SOURCE_DIR_BOARDS)
        if(NOT EXISTS ${FETCHCONTENT_SOURCE_DIR_BOARDS}/${BOARD}/board.cmake)
            message(FATAL_ERROR "No board '${BOARD}' in ${FETCHCONTENT_SOURCE_DIR_BOARDS} (FETCHCONTENT_SOURCE_DIR_BOARDS)")
        endif()
        message(STATUS "boards : ${FETCHCONTENT_SOURCE_DIR_BOARDS}")
        set(boards_SOURCE_DIR ${FETCHCONTENT_SOURCE_DIR_BOARDS})
    else()
        set(tests_boards_searched "")
        foreach(tests_boards_name IN LISTS tests_boards_repositories)
            set(tests_boards_repository https://github.com/Strooom/${tests_boards_name}.git)
            # The pin of this repository, eg. BOARDS_ST_TAG for boards-st
            string(TOUPPER ${tests_boards_name} tests_boards_variable)
            string(REPLACE "-" "_" tests_boards_variable ${tests_boards_variable})
            set(tests_boards_tag ${${tests_boards_variable}_TAG})
            if(NOT tests_boards_tag)
                tests_latest_release(tests_boards_tag ${tests_boards_repository} OPTIONAL)
            endif()
            if(NOT tests_boards_tag)
                list(APPEND tests_boards_searched "${tests_boards_name} (no release yet)")
                continue()
            endif()
            FetchContent_Declare(${tests_boards_name}
                GIT_REPOSITORY ${tests_boards_repository}
                GIT_TAG        ${tests_boards_tag}
                GIT_SHALLOW    TRUE
            )
            FetchContent_Populate(${tests_boards_name})
            if(EXISTS ${${tests_boards_name}_SOURCE_DIR}/${BOARD}/board.cmake)
                message(STATUS "boards : ${tests_boards_name} ${tests_boards_tag}")
                set(boards_SOURCE_DIR ${${tests_boards_name}_SOURCE_DIR})
                break()
            endif()
            list(APPEND tests_boards_searched "${tests_boards_name} ${tests_boards_tag}")
        endforeach()
        if(NOT boards_SOURCE_DIR)
            string(REPLACE ";" ", " tests_boards_searched "${tests_boards_searched}")
            message(FATAL_ERROR "No board '${BOARD}' in the boards repositories : ${tests_boards_searched}")
        endif()
    endif()
    # tests/CMakeLists.txt adds the boards repository from boards_SOURCE_DIR
    include(${boards_SOURCE_DIR}/boards.cmake)
endif()
