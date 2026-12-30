add_library(ant_test_scene STATIC
  src/testing/scene_backend.cpp
  src/testing/scene_backend.hpp
  src/testing/scene_store.hpp
)
target_include_directories(ant_test_scene PUBLIC src)
target_link_libraries(ant_test_scene PUBLIC ant::testing PRIVATE ant_warnings)

ant_add_unit_tests(ant_unit
  src/testing/expect_assert.hpp
  src/main.cpp
  src/changeset/change_accumulator_tests.cpp
  src/component/component_meta_tests.cpp
  src/component/component_vtable_tests.cpp
  src/detail/changeset/change_coalescer_tests.cpp
  src/detail/changeset/change_coalescer_one_to_one_tests.cpp
  src/detail/changeset/change_coalescer_one_many_tests.cpp
  src/detail/changeset/change_coalescer_many_to_many_tests.cpp
  src/detail/changeset/change_coalescer_destruction_tests.cpp
  src/detail/changeset/coalescer_fixture.hpp
  src/detail/changeset/change_executor_tests.cpp
  src/detail/changeset/lifecycle_registry_tests.cpp
  src/detail/core/dynamic_bitset_tests.cpp
  src/detail/store/catalog_tests.cpp
  src/detail/store/scene_backend_tests.cpp
  src/detail/store/entity_registry_tests.cpp
  src/detail/store/entity_traits_tests.cpp
  src/detail/store/env_registry_tests.cpp
  src/detail/store/table_column_tests.cpp
  src/detail/store/table_tests.cpp
  src/detail/query/compiled_query_tests.cpp
  src/detail/query/query_cursor_tests.cpp
  src/detail/query/matches_query_tests.cpp
  src/detail/query/query_layout_tests.cpp
  src/detail/system/system_arguments_tests.cpp
  src/binding_tests.cpp
  src/changeset_tests.cpp
  src/database_tests.cpp
  src/env_tests.cpp
  src/query_tests.cpp
  src/schema_extension_tests.cpp
  src/schema_tests.cpp
  src/type_indexer_tests.cpp
)
target_link_libraries(ant_unit PRIVATE ant_test_scene)
