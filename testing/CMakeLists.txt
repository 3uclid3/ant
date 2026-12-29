add_library(ant_testing STATIC EXCLUDE_FROM_ALL)
add_library(ant::testing ALIAS ant_testing)

target_link_libraries(ant_testing
  PUBLIC
    ant::ant
  PRIVATE
    ant_warnings
)

target_sources(ant_testing
  PUBLIC
    FILE_SET HEADERS
    BASE_DIRS
      include
    FILES
      include/ant.testing/component.hpp
      include/ant.testing/database_scene_backend.hpp
      include/ant.testing/doctest.hpp
      include/ant.testing/detail/scene/description.hpp
      include/ant.testing/detail/scene/parser.hpp
      include/ant.testing/detail/scene/plan.hpp
      include/ant.testing/detail/scene/relation.hpp
      include/ant.testing/scene.hpp
      include/ant.testing/scene_error.hpp
      include/ant.testing/scene_text.hpp
      include/ant.testing/system.hpp
  PRIVATE
    src/component.cpp
    src/database_scene_backend.cpp
)

if(ANT_BUILD_TESTS)
  add_subdirectory(tests)
endif()
