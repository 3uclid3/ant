include(FetchContent)

FetchContent_Declare(
  doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG        v2.5.3
)
FetchContent_MakeAvailable(doctest)
include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)

function(_ant_add_runtime_tests target label)
  add_executable(${target} ${ARGN})
  target_link_libraries(${target} PRIVATE ant_warnings ant::testing doctest::doctest)
  target_compile_definitions(${target} PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
  target_compile_options(${target} PRIVATE -fexceptions) # doctest REQUIRE
  doctest_discover_tests(${target} PROPERTIES LABELS ${label})
  add_test(NAME ${target}_all COMMAND ${target})
  set_tests_properties(${target}_all PROPERTIES LABELS "${label};aggregate")
endfunction()

function(ant_add_unit_tests target)
  _ant_add_runtime_tests(${target} unit ${ARGN})
endfunction()

function(ant_add_integration_tests target)
  _ant_add_runtime_tests(${target} integration ${ARGN})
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
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/${source}/${name}.cpp")
  add_library(${target} OBJECT EXCLUDE_FROM_ALL "${source}")
  target_link_libraries(${target} PRIVATE ant_warnings ant::ant ant::testing)
  if(NOT expect_failure)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${target})
  else()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
      "-Dbuild_dir=${CMAKE_BINARY_DIR}" "-Dtarget=${target}" "-Dsource=${source}"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckCompileFailure.cmake")
  endif()
  set_tests_properties(${name} PROPERTIES LABELS compile)
endfunction()

function(ant_compile_test name path)
  _ant_add_compile_test(${name} "${path}" FALSE)
endfunction()

function(ant_compile_fail_test name path)
  _ant_add_compile_test(${name} "${path}" TRUE)
endfunction()

function(ant_add_header_tests library)
  get_target_property(base_dir ${library} HEADER_DIRS)
  get_target_property(headers ${library} HEADER_SET)
  foreach(file IN LISTS headers)
    file(RELATIVE_PATH header "${base_dir}" "${file}")
    if(header MATCHES "/detail/")
      continue()
    endif()

    string(REPLACE "/" "." name "${header}")
    set(target ant_compile.header.${name})
    set(source "${CMAKE_CURRENT_BINARY_DIR}/headers/${header}.cpp")
    file(GENERATE OUTPUT "${source}" CONTENT "#include <${header}>\n")
    add_library(${target} OBJECT EXCLUDE_FROM_ALL "${source}")
    target_link_libraries(${target} PRIVATE ant_warnings ${library})
    if(header STREQUAL "ant.testing/doctest.hpp")
      target_link_libraries(${target} PRIVATE doctest::doctest)
    endif()

    add_test(NAME header/${header} COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${target})
    set_tests_properties(header/${header} PROPERTIES LABELS "compile;header")
  endforeach()
endfunction()
