#include <ant/schema.hpp>

#include <algorithm>

#include <ant/detail/core/assert.hpp>

namespace ant {

auto schema::builder::define_impl(const component_options& options, component_meta&& meta) -> void
{
    ANT_ASSERT(std::ranges::none_of(_components, [&meta](const auto& m) { return m.index == meta.index; }), "Component already defined");

    if (options.stride_per_block)
    {
        meta.stride_per_block = *options.stride_per_block;
    }

    _components.emplace_back(std::move(meta));
}

auto schema::builder::define_impl(const relation_options&, relation_meta&& meta) -> void
{
    ANT_ASSERT(std::ranges::none_of(_relations, [&meta](const auto& m) { return m.index == meta.index; }), "Relation already defined");

    _relations.emplace_back(std::move(meta));
}

auto schema::builder::build() -> schema
{
    auto less = []<typename Meta>(const Meta& a, const Meta& b) {
        return a.index < b.index;
    };

    std::ranges::sort(_components, less);
    std::ranges::sort(_relations, less);

    _components.shrink_to_fit();
    _relations.shrink_to_fit();

    auto sparcify = []<typename Meta>(detail::vector<Meta>& dense, detail::vector<Meta*>& sparse) {
        if (!dense.empty())
        {
            sparse.resize(dense.back().index + 1, nullptr);

            for (Meta& meta : dense)
            {
                sparse[meta.index] = &meta;
            }
        }
    };

    schema result;
    result._component_dense = std::move(_components);
    result._relation_dense = std::move(_relations);

    sparcify(result._relation_dense, result._relation_sparse);
    sparcify(result._component_dense, result._component_sparse);

    if (!result._component_dense.empty())
    {
        result._components.resize(result._component_dense.back().index + 1, false);
        result._relation_member_components.resize(result._component_dense.back().index + 1, false);
    }

    for (const component_meta& component : result._component_dense)
    {
        result._components.set(component.index);
    }

    for (const relation_meta& relation : result._relation_dense)
    {
        const auto first = relation.first.relation_member;
        const auto second = relation.second.relation_member;

        result._relation_member_components.set(first);
        result._relations_by_member[first] = relation.index;

        result._relation_member_components.set(second);
        result._relations_by_member[second] = relation.index;
    }

    return result;
}

auto schema::is_component_defined(component_index index) const noexcept -> bool
{
    return index < _component_sparse.size() && _component_sparse[index] != nullptr;
}

auto schema::is_relation_defined(relation_index index) const noexcept -> bool
{
    return index < _relation_sparse.size() && _relation_sparse[index] != nullptr;
}

auto schema::component_meta_of(component_index index) const noexcept -> const component_meta&
{
    ANT_ASSERT(is_component_defined(index), "Component undefined");
    return *_component_sparse[static_cast<std::size_t>(index)];
}

auto schema::relation_meta_of(relation_index index) const noexcept -> const relation_meta&
{
    ANT_ASSERT(is_relation_defined(index), "Relation undefined");
    return *_relation_sparse[static_cast<std::size_t>(index)];
}

auto schema::relation_member_component_bitset() const noexcept -> const component_bitset&
{
    return _relation_member_components;
}

auto schema::relation_from_member(component_index member) const noexcept -> const relation_meta&
{
    ANT_ASSERT(_relation_member_components.test(member), "Expected a relation member");
    const relation_index index = _relations_by_member.at(member);
    return relation_meta_of(index);
}

auto schema::component_empty() const noexcept -> bool
{
    return component_count() == 0;
}

auto schema::component_count() const noexcept -> component_index
{
    return _component_dense.size();
}

auto schema::component_range() const noexcept -> component_index
{
    return _component_dense.empty() ? 0 : _component_dense.back().index + 1;
}

auto schema::relation_empty() const noexcept -> bool
{
    return relation_count() == 0;
}

auto schema::relation_count() const noexcept -> relation_index
{
    return _relation_dense.size();
}

auto schema::relation_range() const noexcept -> relation_index
{
    return _relation_dense.empty() ? 0 : _relation_dense.back().index + 1;
}

} // namespace ant
