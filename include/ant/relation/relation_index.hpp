#pragma once

#include <ant/concepts.hpp>
#include <ant/type_indexer.hpp>

namespace ant {

class relation_indexer : private basic_type_indexer<relation_indexer>
{
public:
    using basic_type_indexer::index_type;
    using basic_type_indexer::npos;

    template<relation T>
    [[nodiscard]] static auto get() noexcept -> index_type;
};

using relation_index = relation_indexer::index_type;

template<relation T>
auto relation_indexer::get() noexcept -> index_type
{
    return basic_type_indexer::get<T>();
}

} // namespace ant
