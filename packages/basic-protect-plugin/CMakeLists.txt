# The Endstone plugin: lifecycle, registration, commands and events. Logic belongs in the core package.
string(TOUPPER ${PROJECT_NAME} PROJECT_NAME_UPPER)
configure_file(src/version.h.in version.h)

# Every src/**/*.cpp is part of the plugin: add a file, re-run cmake, done.
file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
endstone_add_plugin(${PROJECT_NAME} ${PLUGIN_SOURCES})
# The file name always carries the version: endstone_basic_protect-v<version>.so / .dll (the .pdb follows on Windows).
# The version is the one in the root project(...), which is also the version Endstone shows in-game, so the file
# name and the plugin cannot disagree. The server only needs the "endstone_" prefix (added by endstone_add_plugin)
# and the .so/.dll extension. The binary lands at the top of the build folder.
set_target_properties(${PROJECT_NAME} PROPERTIES
        OUTPUT_NAME "basic_protect-v${PROJECT_VERSION}"
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
        PDB_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
target_include_directories(${PROJECT_NAME} PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
# Treat the SDK headers as system headers so compiler warnings come only from this project's own code.
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${endstone_SOURCE_DIR}/include)
target_link_libraries(${PROJECT_NAME} PRIVATE basic_protect_core)
basic_protect_set_warnings(${PROJECT_NAME})
