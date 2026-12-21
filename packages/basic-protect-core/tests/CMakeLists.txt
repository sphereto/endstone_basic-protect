# Every tests/**/test_*.cpp is picked up automatically (re-run cmake after adding one).
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

add_executable(basic_protect_tests ${TEST_SOURCES})
target_include_directories(basic_protect_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(basic_protect_tests PRIVATE basic_protect_core)
basic_protect_set_warnings(basic_protect_tests)

add_test(NAME basic_protect_tests COMMAND basic_protect_tests)
