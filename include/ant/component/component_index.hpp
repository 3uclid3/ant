#pragma once

#include <ant/concepts.hpp>
#include <ant/type_indexer.hpp>

namespace ant {

class component_indexer : private basic_type_indexer<component_indexer>
{
public:
    using basic_type_indexer::index_type;
    using basic_type_indexer::npos;

    template<component T>
    [[nodiscard]] static auto get() noexcept -> index_type;
};

using component_index = component_indexer::index_type;

template<component T>
auto component_indexer::get() noexcept -> index_type
{
    return basic_type_indexer::get<T>();
}

} // namespace ant
