#include <algorithm>

#include <ant.testing/scene_error.hpp>

#include "scene_backend.hpp"

namespace ant::detail {

scene_backend::scene_backend(const schema& types, detail::entity_registry& registry, detail::catalog& tables)
    : _types(types), _registry(registry), _tables(tables)
{
}

auto scene_backend::begin(std::size_t count) -> void
{
    _rows.clear();
    _rows.resize(count);
    _memberships.clear();
}

auto scene_backend::add(std::size_t owner, const relation_end_meta& end, cardinality limit, std::size_t partner) -> void
{
    auto it = std::ranges::find_if(_memberships, [&](const membership& m) { return m.owner == owner && m.end == &end; });
    if (it == _memberships.end())
    {
        _memberships.push_back({owner, &end, {partner}});
    }
    else if (limit == cardinality::one || std::ranges::contains(it->partners, partner))
    {
        throw testing::scene_error("duplicate or conflicting scene link");
    }
    else
    {
        it->partners.push_back(partner);
    }
}

auto scene_backend::build(std::span<entity> entities) -> void
{
    for (auto& e : entities)
    {
        e = _registry.create();
    }

    for (const auto& m : _memberships)
    {
        std::vector<entity> partners;
        for (auto index : m.partners)
        {
            partners.push_back(entities[index]);
        }
        const auto& meta = _types.component_meta_of(m.end->relation_member);
        _rows[m.owner].push_back(m.end->vtable.construct(meta, partners));
    }

    for (std::size_t i = 0; i < entities.size(); ++i)
    {
        auto& row = _rows[i];
        if (row.empty())
        {
            continue;
        }
        std::ranges::sort(row, {}, [](const auto& ctor) { return ctor.meta->index; });
        component_bitset bits;
        bits.resize(row.back().meta->index + 1);
        for (const auto& ctor : row)
        {
            bits.set(ctor.meta->index);
        }
        const auto table = _tables.ensure_of(bits);
        const auto index = _tables.at(table).insert(entities[i], row);
        _registry.relocate(entities[i], {.table = table, .row = index});
    }
}

} // namespace ant::detail
