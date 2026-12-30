#include <ant/detail/core/type_indexer.hpp>
#include <doctest/doctest.h>

namespace ant::detail {

TEST_CASE("basic_type_indexer: each tag assigns indices in its own order")
{
    using first = basic_type_indexer<struct first_tag>;
    using second = basic_type_indexer<struct second_tag>;

    CHECK_EQ(first::get<int>(), 0u);
    CHECK_EQ(first::get<float>(), 1u);
    CHECK_EQ(second::get<float>(), 0u);
    CHECK_EQ(second::get<int>(), 1u);
}

} // namespace ant::detail
