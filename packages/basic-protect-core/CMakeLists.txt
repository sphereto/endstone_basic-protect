# Logic and data with no Endstone dependency. It gets no Endstone include path, so an SDK include fails to compile.
# Every src/**/*.cpp is picked up automatically (re-run cmake after adding one).
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)

# SQLite amalgamation (public domain, vendored in third_party/sqlite). Compiled as C without this project's warning
# flags. Extension loading is compiled out, so no libdl is needed, and double-quoted strings are not accepted as text.
add_library(basic_protect_sqlite STATIC ${PROJECT_SOURCE_DIR}/third_party/sqlite/sqlite3.c)
target_include_directories(basic_protect_sqlite SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/third_party/sqlite)
target_compile_definitions(basic_protect_sqlite PRIVATE SQLITE_THREADSAFE=1 SQLITE_OMIT_LOAD_EXTENSION SQLITE_DQS=0
                           SQLITE_DEFAULT_MEMSTATUS=0 SQLITE_OMIT_DEPRECATED)
set_target_properties(basic_protect_sqlite PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(basic_protect_sqlite PUBLIC Threads::Threads m)
endif()

add_library(basic_protect_core STATIC ${CORE_SOURCES})
target_link_libraries(basic_protect_core PUBLIC basic_protect_sqlite)
# toml++ (MIT, vendored single header) is used by the config parser only. SYSTEM keeps its warnings out of our build.
target_include_directories(basic_protect_core SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/tomlplusplus)
target_include_directories(basic_protect_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
# Linked into the plugin's shared library.
set_target_properties(basic_protect_core PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
basic_protect_set_warnings(basic_protect_core)

# Endstone builds with libc++ on Linux, so the core must use the same standard library.
if(NOT BASIC_PROTECT_BUILD_TESTS AND UNIX AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(basic_protect_core PRIVATE -stdlib=libc++)
endif()

if(BASIC_PROTECT_BUILD_TESTS)
    if(BASIC_PROTECT_SANITIZE AND NOT MSVC)
        target_compile_options(basic_protect_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(basic_protect_core PUBLIC -fsanitize=address,undefined)
    endif()
    add_subdirectory(tests)
endif()
