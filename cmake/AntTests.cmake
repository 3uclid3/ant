include(FetchContent)

FetchContent_Declare(
  doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG        v2.5.2
)
FetchContent_MakeAvailable(doctest)
include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)

function(ant_add_unit_tests target)
  add_executable(${target} ${ARGN})
  target_link_libraries(${target} PRIVATE ant_warnings ant::testing doctest::doctest)
  target_compile_definitions(${target} PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
  target_compile_options(${target} PRIVATE -fexceptions) # doctest REQUIRE
  doctest_discover_tests(${target} PROPERTIES LABELS unit)
endfunction()

function(_ant_add_compile_test name path expect_failure)
  set(target ant_compile.${name})
  if(expect_failure)
    string(APPEND target .fail)
  endif()

  set(source src)
  if(NOT path STREQUAL "")
    string(APPEND source "/${path}")
  endif()
  add_library(${target} OBJECT EXCLUDE_FROM_ALL ${source}/${name}.cpp)
  target_link_libraries(${target} PRIVATE ant_warnings ant::ant ant::testing)
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${target})
  set_tests_properties(${name} PROPERTIES LABELS compile WILL_FAIL ${expect_failure})
endfunction()

function(ant_compile_test name path)
  _ant_add_compile_test(${name} "${path}" FALSE)
endfunction()

function(ant_compile_fail_test name path)
  _ant_add_compile_test(${name} "${path}" TRUE)
endfunction()
