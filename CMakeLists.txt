cmake_minimum_required(VERSION 3.22)

# The release workflow rewrites the VERSION below. Keep this line's shape intact.
project(basic_protect VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BASIC_PROTECT_BUILD_TESTS "Build the unit tests (no Endstone download needed)" OFF)
option(BASIC_PROTECT_WARNINGS_AS_ERRORS "Treat compiler warnings in this project's code as errors" OFF)
option(BASIC_PROTECT_SANITIZE "Build the tests with AddressSanitizer and UBSan (Linux/macOS, GCC or Clang)" OFF)

# Compiler warnings for this project's own code (not for the Endstone SDK).
function(basic_protect_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if(BASIC_PROTECT_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(BASIC_PROTECT_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()


if(BASIC_PROTECT_BUILD_TESTS)
    enable_testing()
else()
    # Pinned Endstone release. Bump it together with the API version you target.
    set(ENDSTONE_VERSION "v0.11.18" CACHE STRING "Endstone release tag")

    include(FetchContent)
    FetchContent_Declare(
            endstone
            GIT_REPOSITORY https://github.com/EndstoneMC/endstone.git
            GIT_TAG ${ENDSTONE_VERSION}
    )
    FetchContent_MakeAvailable(endstone)
endif()

# One folder per package under packages/. The core builds without Endstone; the plugin adapts it to the server.
add_subdirectory(packages/basic-protect-core)
if(NOT BASIC_PROTECT_BUILD_TESTS)
    add_subdirectory(packages/basic-protect-plugin)
endif()
