#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <ant.testing/doctest.hpp>

auto main(int argc, char** argv) -> int
{
    ant::testing::install_default_assert_handler();
    return doctest::Context(argc, argv).run();
}
