add_library(ant_reflection STATIC EXCLUDE_FROM_ALL)
add_library(ant::reflection ALIAS ant_reflection)

target_link_libraries(ant_reflection
  PUBLIC
    ant::ant
  PRIVATE
    ant_warnings
)
target_compile_definitions(ant_reflection PUBLIC ANT_REFLECTION_ENABLED=1)

target_sources(ant_reflection
  PUBLIC
    FILE_SET HEADERS
    BASE_DIRS
      include
    FILES
      include/ant/reflection/component.hpp
      include/ant/reflection/const_value_ref.hpp
      include/ant/reflection/detail/component_vtable.hpp
      include/ant/reflection/detail/descriptor.hpp
      include/ant/reflection/detail/members.hpp
      include/ant/reflection/detail/relation_vtable.hpp
      include/ant/reflection/detail/type_name.hpp
      include/ant/reflection/field.hpp
      include/ant/reflection/for_each_field.hpp
      include/ant/reflection/registry.hpp
      include/ant/reflection/relation.hpp
      include/ant/reflection/relation_view.hpp
      include/ant/reflection/schema_extension.hpp
      include/ant/reflection/type.hpp
  PRIVATE
    src/component.cpp
    src/registry.cpp
    src/relation.cpp
    src/schema_extension.cpp
)

if(ANT_BUILD_TESTS)
  add_subdirectory(tests)
endif()
