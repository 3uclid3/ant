ant_add_header_tests(ant::scheduler)

ant_add_unit_tests(ant_scheduler_unit
  src/main.cpp
  src/scheduler_tests.cpp
)
target_link_libraries(ant_scheduler_unit PRIVATE ant::scheduler)
