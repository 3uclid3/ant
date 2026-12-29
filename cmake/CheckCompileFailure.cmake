file(STRINGS "${source}" header LIMIT_COUNT 1)
if(NOT header MATCHES "^// expected-error: +([^ ].*)$")
  message(FATAL_ERROR "Start ${source} with // expected-error: <regex>")
endif()
set(diagnostic "${CMAKE_MATCH_1}")

set(ENV{LC_ALL} C)
set(ENV{GCC_COLORS} "")
execute_process(
  COMMAND "${CMAKE_COMMAND}" --build "${build_dir}" --target "${target}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE output
)

if(result STREQUAL "0")
  message(FATAL_ERROR "${target} compiled successfully. Expected error matching '${diagnostic}'")
endif()

string(REGEX MATCH ": (fatal )?error: ([^\r\n]+)" error_line "${output}")
set(reason "${CMAKE_MATCH_2}")
if(NOT error_line OR NOT reason MATCHES "${diagnostic}")
  message(FATAL_ERROR "Expected first error matching '${diagnostic}' for ${target}\n${output}")
endif()
message(STATUS "Matched error: ${reason}")
