ant_add_unit_tests(ant_reflection_unit
  src/main.cpp
  src/type_tests.cpp
  src/schema_extension_tests.cpp
)
target_link_libraries(ant_reflection_unit PRIVATE ant::reflection)

ant_add_integration_tests(ant_reflection_integration
  src/main.cpp
  src/component_tests.cpp
  src/relation_tests.cpp
  src/registry_tests.cpp
)
target_link_libraries(ant_reflection_integration PRIVATE ant::reflection)
