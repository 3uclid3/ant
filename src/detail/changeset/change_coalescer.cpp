#include <ant/detail/changeset/change_coalescer.hpp>

#include <algorithm>
#include <cstdlib>

#include <ant/change_accumulator.hpp>
#include <ant/detail/changeset/change_accumulator_consumer.hpp>
#include <ant/detail/core/algorithm.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_location.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

auto change_coalescer::entity_pair_hash::operator()(const std::pair<entity, entity>& pair) const noexcept -> std::size_t
{
    const auto first = std::hash<entity>{}(pair.first);
    const auto second = std::hash<entity>{}(pair.second);
    return first ^ (second + 0x9e3779b9u + (first << 6) + (first >> 2));
}

template<typename T>
auto change_coalescer::coalescing_relation::links_as() -> T&
{
    if (std::holds_alternative<std::monostate>(links))
    {
        links.emplace<T>();
    }

    return std::get<T>(links);
}

template<typename T>
auto change_coalescer::coalescing_relation::links_if() const noexcept -> const T*
{
    return std::get_if<T>(&links);
}

template<typename T>
auto change_coalescer::coalescing_relation::links_if() noexcept -> T*
{
    return std::get_if<T>(&links);
}

change_coalescer::change_coalescer(const schema& schema, entity_registry& entity_registry, catalog& catalog)
    : _schema(schema)
    , _entity_registry(entity_registry)
    , _catalog(catalog)
{
}

auto change_coalescer::consume(change_accumulator& accumulator) -> void
{
    for (change& c : change_accumulator_consumer::changes(accumulator))
    {
        std::visit([this](auto& value) { consume_change(value); }, c);
    }

    change_accumulator_consumer::clear(accumulator);
}

auto change_coalescer::coalesce() -> coalesced_changes
{
    coalesce_destroy_entity_relations();
    coalesce_relations();
    coalesce_entities();

    return std::move(_changes);
}

auto change_coalescer::consume_change(destroy_change& change) -> void
{
    if (is_being_destroyed(change.entity))
    {
        return;
    }

    const entity_location location = _entity_registry.locate(change.entity);

    coalesced_destroy_entity_change coalesced_change{.entity = change.entity, .logical_detach_components = {}};

    if (location != entity_location::invalid)
    {
        coalesced_change.logical_detach_components = _catalog.at(location.table).components();
    }

    _changes.destroy_entities.emplace_back(std::move(coalesced_change));
    _changing_entities.erase(change.entity); // destroy has priority, make sure we dont insert afterward
}

auto change_coalescer::consume_change(attach_change& change) -> void
{
    if (is_being_destroyed(change.entity))
    {
        return;
    }

    coalescing_entity& entity = ensure_entity(change.entity);

    // detach has priority, ignore the attach
    if (entity.detach_components.test(change.ctor.meta->index))
    {
        return;
    }

    if (!entity.attach_components.test(change.ctor.meta->index))
    {
        entity.attach_components.set_safe(change.ctor.meta->index);
        entity.attach_component_ctors.emplace_back(std::move(change.ctor));
    }
}

auto change_coalescer::consume_change(detach_change& change) -> void
{
    if (is_being_destroyed(change.entity))
    {
        return;
    }

    coalescing_entity& entity = ensure_entity(change.entity);

    // detach has priority, remove attach
    if (entity.attach_components.test(change.meta->index))
    {
        ranges::remove_one_if(entity.attach_component_ctors, [&change](const auto& ctor) { return change.meta == ctor.meta; });
        entity.attach_components.reset_safe(change.meta->index);
    }

    entity.detach_components.set_safe(change.meta->index);
}

auto change_coalescer::consume_change(link_one_to_one_change& change) -> void
{
    if (is_being_destroyed(change.first, change.second))
    {
        return;
    }

    auto& links = _changing_relations[change.relation->index].links_as<coalescing_link_relation_one_to_one>();
    if (links.link_first_to_second.contains(change.first) || links.link_second_to_first.contains(change.second))
    {
        return;
    }

    links.link_first_to_second.emplace(change.first, change.second);
    links.link_second_to_first.emplace(change.second, change.first);
}

auto change_coalescer::consume_change(link_one_to_many_change& change) -> void
{
    consume_one_many_link(change.relation->index, change.first, change.second);
}

auto change_coalescer::consume_change(link_many_to_one_change& change) -> void
{
    consume_one_many_link(change.relation->index, change.second, change.first);
}

auto change_coalescer::consume_change(link_many_to_many_change& change) -> void
{
    if (!is_being_destroyed(change.first, change.second))
    {
        auto& links = _changing_relations[change.relation->index].links_as<coalescing_link_relation_many_to_many>();
        links.emplace(change.first, change.second);
    }
}

auto change_coalescer::consume_change(unlink_one_to_one_change& change) -> void
{
    consume_unlink(change.relation->index, change.first, change.second);
}

auto change_coalescer::consume_change(unlink_one_to_many_change& change) -> void
{
    consume_unlink(change.relation->index, change.first, change.second);
}

auto change_coalescer::consume_change(unlink_many_to_one_change& change) -> void
{
    consume_unlink(change.relation->index, change.second, change.first);
}

auto change_coalescer::consume_change(unlink_many_to_many_change& change) -> void
{
    consume_unlink(change.relation->index, change.first, change.second);
}

auto change_coalescer::consume_change(set_change& change) -> void
{
    const component_meta* meta = change.ctor.meta;

    if (std::ranges::none_of(_changes.unset_envs, [meta](const auto& c) { return c.meta == meta; }) && std::ranges::none_of(_changes.set_envs, [meta](const auto& c) { return c.ctor.meta == meta; }))
    {
        _changes.set_envs.emplace_back(std::move(change));
    }
}

auto change_coalescer::consume_change(unset_change& change) -> void
{
    const component_meta* meta = change.meta;

    if (const auto it = std::ranges::find_if(_changes.set_envs, [meta](auto&& c) { return c.ctor.meta == meta; }); it != _changes.set_envs.end())
    {
        _changes.set_envs.erase(it);
    }

    if (std::ranges::none_of(_changes.unset_envs, [meta](auto&& c) { return c.meta == meta; }))
    {
        _changes.unset_envs.emplace_back(std::move(change));
    }
}

auto change_coalescer::consume_one_many_link(relation_index index, entity parent, entity child) -> void
{
    if (is_being_destroyed(parent, child))
    {
        return;
    }

    auto& links = _changing_relations[index].links_as<coalescing_link_relation_one_many>();
    if (links.claimed_children.emplace(child).second)
    {
        links.children_by_parent[parent].push_back(child);
    }
}

auto change_coalescer::consume_unlink(relation_index index, entity first, entity second) -> void
{
    if (!is_being_destroyed(first, second))
    {
        _changing_relations[index].unlinks.emplace(first, second);
    }
}

auto change_coalescer::coalesce_destroy_entity_relations() -> void
{
    const component_bitset rel_member_components = _schema.rel_member_component_bitset();

    for (auto&& change : _changes.destroy_entities)
    {
        const auto loc = _entity_registry.locate(change.entity);
        if (loc == entity_location::invalid)
        {
            continue;
        }

        const table& tbl = _catalog.at(loc.table);
        const component_bitset current_rel_member_components = tbl.components() & rel_member_components;
        if (current_rel_member_components.none())
        {
            continue;
        }

        current_rel_member_components.for_each_set([this, &change, &tbl, loc](auto cmp_idx) {
            const relation_meta& meta = _schema.rel_member_relation(cmp_idx);
            const relation_end_meta& self_end_meta = meta.end_from_rel_member(cmp_idx);
            const relation_end_meta& opposite_end_meta = meta.opposite_end_from_rel_member(cmp_idx);

            std::span related = self_end_meta.vtable.read(tbl, loc.row);

            if (self_end_meta.cardinality == cardinality::one)
            {
                for (entity e : related)
                {
                    if (std::ranges::none_of(_changes.destroy_entities, [e](const auto& change) { return change.entity == e; }))
                    {
                        _changing_entities[e].detach_components.set_safe(opposite_end_meta.rel_member);
                    }
                }
            }
            else
            {
                for (entity e : related)
                {
                    if (std::ranges::any_of(_changes.destroy_entities, [e](const auto& change) { return change.entity == e; }))
                    {
                        continue;
                    }

                    ensure_many_end_change(e, opposite_end_meta).removes.push_back(change.entity);
                }
            }
        });
    }
}

auto change_coalescer::coalesce_one_to_one_relations() -> void
{
    for (const auto& [index, relation] : _changing_relations)
    {
        const auto& meta = _schema.relation_meta_of(index);
        if (meta.first.cardinality != cardinality::one || meta.second.cardinality != cardinality::one)
        {
            continue;
        }

        const auto& member_on_first = meta.first;
        const auto& member_on_second = meta.second;

        for (const auto& [first, second] : relation.unlinks)
        {
            if (is_being_destroyed(first, second))
            {
                continue;
            }

            const auto loc = _entity_registry.locate(first);
            if (loc == entity_location::invalid)
            {
                continue;
            }

            const table& tbl = _catalog.at(loc.table);
            if (!tbl.components().test(member_on_first.rel_member) || member_on_first.vtable.read(tbl, loc.row).front() != second)
            {
                continue;
            }

            _changing_entities[first].detach_components.set_safe(member_on_first.rel_member);
            _changing_entities[second].detach_components.set_safe(member_on_second.rel_member);
        }

        const auto* links = relation.links_if<coalescing_link_relation_one_to_one>();
        if (!links)
        {
            continue;
        }

        auto can_link = [this](entity owner, [[maybe_unused]] entity partner, const relation_end_meta& end) {
            const auto loc = _entity_registry.locate(owner);
            if (loc == entity_location::invalid || !_catalog.at(loc.table).components().test(end.rel_member))
            {
                return true;
            }

            const auto it = _changing_entities.find(owner);
            if (it != _changing_entities.end() && it->second.detach_components.test(end.rel_member))
            {
                return true;
            }

            ANT_ASSERT(end.vtable.read(_catalog.at(loc.table), loc.row).front() == partner, "Endpoint already linked to a different partner");
            return false;
        };

        auto link_end = [this](entity owner, entity partner, const relation_end_meta& end) {
            auto& changing = _changing_entities[owner];
            if (changing.detach_components.test(end.rel_member))
            {
                changing.detach_components.reset_safe(end.rel_member);
                _changes.relation_one_end_changes.push_back({
                    .rel_member = end.rel_member,
                    .owner = owner,
                    .partner = partner,
                    .update = end.vtable.replace,
                });
                return;
            }

            changing.attach_components.set_safe(end.rel_member);
            changing.attach_component_ctors.emplace_back(end.vtable.construct(
                _schema.component_meta_of(end.rel_member),
                std::span{&partner, 1}));
        };

        for (const auto& [first, second] : links->link_first_to_second)
        {
            if (is_being_destroyed(first, second) || relation.unlinks.contains({first, second}))
            {
                continue;
            }

            if (!can_link(first, second, member_on_first) || !can_link(second, first, member_on_second))
            {
                continue;
            }

            link_end(first, second, member_on_first);
            link_end(second, first, member_on_second);
        }
    }
}

auto change_coalescer::coalesce_one_many_relations() -> void
{
    for (auto& [index, relation] : _changing_relations)
    {
        const auto& meta = _schema.relation_meta_of(index);
        if (meta.first.cardinality == meta.second.cardinality)
        {
            continue;
        }

        const relation_end parent_role = meta.first.cardinality == cardinality::one ? relation_end::first : relation_end::second;
        const auto& parent_end = meta.end(parent_role);
        const auto& child_end = meta.opposite_end(parent_role);

        for (const auto& [parent, child] : relation.unlinks)
        {
            if (is_being_destroyed(parent, child))
            {
                continue;
            }

            const entity_location loc = _entity_registry.locate(child);
            if (loc == entity_location::invalid)
            {
                continue;
            }

            const table& tbl = _catalog.at(loc.table);
            if (!tbl.components().test(child_end.rel_member) || child_end.vtable.read(tbl, loc.row).front() != parent)
            {
                continue;
            }

            _changing_entities[child].detach_components.set_safe(child_end.rel_member);
            ensure_many_end_change(parent, parent_end).removes.push_back(child);
        }

        auto* links = relation.links_if<coalescing_link_relation_one_many>();
        if (!links)
        {
            continue;
        }

        for (auto& [parent, children] : links->children_by_parent)
        {
            if (is_being_destroyed(parent))
            {
                continue;
            }

            std::erase_if(children, [&](entity child) {
                if (is_being_destroyed(child) || relation.unlinks.contains({parent, child}))
                {
                    return true;
                }

                const auto loc = _entity_registry.locate(child);
                if (loc == entity_location::invalid || !_catalog.at(loc.table).components().test(child_end.rel_member))
                {
                    auto& changing_child = _changing_entities[child];
                    changing_child.attach_components.set_safe(child_end.rel_member);
                    changing_child.attach_component_ctors.emplace_back(child_end.vtable.construct(
                        _schema.component_meta_of(child_end.rel_member),
                        std::span{&parent, 1}));
                    return false;
                }

                const auto it = _changing_entities.find(child);
                if (it == _changing_entities.end() || !it->second.detach_components.test(child_end.rel_member))
                {
                    ANT_ASSERT(child_end.vtable.read(_catalog.at(loc.table), loc.row).front() == parent, "Child already linked to a different parent");
                    return true;
                }

                it->second.detach_components.reset_safe(child_end.rel_member);
                _changes.relation_one_end_changes.push_back({
                    .rel_member = child_end.rel_member,
                    .owner = child,
                    .partner = parent,
                    .update = child_end.vtable.replace,
                });
                return false;
            });
            if (!children.empty())
            {
                insert_many_end(parent, parent_end, children);
            }
        }
    }
}

auto change_coalescer::coalesce_many_to_many_relations() -> void
{
    for (const auto& [index, relation] : _changing_relations)
    {
        const auto& meta = _schema.relation_meta_of(index);
        if (meta.first.cardinality != cardinality::many || meta.second.cardinality != cardinality::many)
        {
            continue;
        }

        // Reciprocal memberships describe the same pair, so one lookup decides both ends.
        const auto linked = [&](entity first, entity second) {
            const auto loc = _entity_registry.locate(first);
            if (loc == entity_location::invalid)
            {
                return false;
            }

            const auto& tbl = _catalog.at(loc.table);
            return tbl.components().test(meta.first.rel_member)
                   && std::ranges::contains(meta.first.vtable.read(tbl, loc.row), second);
        };

        for (const auto& [first, second] : relation.unlinks)
        {
            if (is_being_destroyed(first, second) || !linked(first, second))
            {
                continue;
            }

            ensure_many_end_change(first, meta.first).removes.push_back(second);
            ensure_many_end_change(second, meta.second).removes.push_back(first);
        }

        const auto* links = relation.links_if<coalescing_link_relation_many_to_many>();
        if (!links)
        {
            continue;
        }

        unordered_map<entity, vector<entity>> seconds_by_first;
        unordered_map<entity, vector<entity>> firsts_by_second;
        for (const auto& [first, second] : *links)
        {
            if (is_being_destroyed(first, second) || relation.unlinks.contains({first, second}) || linked(first, second))
            {
                continue;
            }

            seconds_by_first[first].push_back(second);
            firsts_by_second[second].push_back(first);
        }

        for (const auto& [first, seconds] : seconds_by_first)
        {
            insert_many_end(first, meta.first, seconds);
        }
        for (const auto& [second, firsts] : firsts_by_second)
        {
            insert_many_end(second, meta.second, firsts);
        }
    }
}

auto change_coalescer::coalesce_relations() -> void
{
    coalesce_one_to_one_relations();
    coalesce_one_many_relations();
    coalesce_many_to_many_relations();
    _changing_relations.clear();

    std::erase_if(_changes.relation_many_end_changes, [this](const auto& change) {
        if (!change.inserts.empty())
        {
            return false;
        }

        const auto loc = _entity_registry.locate(change.owner);
        ANT_ASSERT(loc != entity_location::invalid);

        const relation_meta& rel = _schema.rel_member_relation(change.rel_member);
        std::span related = rel.end_from_rel_member(change.rel_member).vtable.read(_catalog.at(loc.table), loc.row);

        if (related.size() != change.removes.size())
        {
            return false;
        }

        ANT_ASSERT(std::ranges::all_of(related, [&change](entity e) { return std::ranges::contains(change.removes, e); }));

        _changing_entities[change.owner].detach_components.set_safe(change.rel_member);

        return true;
    });
}

auto change_coalescer::coalesce_entities() -> void
{
    for (auto&& [e, coalesce_e] : _changing_entities)
    {
        if (coalesce_e.attach_components.none() && coalesce_e.detach_components.none())
        {
            continue;
        }

        const auto loc = _entity_registry.locate(e);

        const component_bitset old_components = loc == entity_location::invalid ? component_bitset{} : _catalog.at(loc.table).components();

        component_bitset logical_attach_components = coalesce_e.attach_components;
        logical_attach_components.and_not(old_components);
        component_bitset logical_detach_components = coalesce_e.detach_components & old_components;

        component_bitset bitset = old_components;
        bitset |= logical_attach_components;
        bitset.and_not(logical_detach_components);

        vector<component_construct> ctors{std::move(coalesce_e.attach_component_ctors)};
        ctors.reserve(bitset.count());
        bitset.for_each_set([this, &coalesce_e, &ctors](std::size_t component_index) {
            if (!coalesce_e.attach_components.test(component_index))
            {
                ctors.emplace_back(component_construct{.meta = &_schema.component_meta_of(component_index)});
            }
        });
        ANT_ASSERT(ctors.size() == bitset.count(), "ctors size ({}) does not match bitset count ({})", ctors.size(), bitset.count());

        std::ranges::sort(ctors, [](const auto& a, const auto& b) { return a.meta->index < b.meta->index; });

        _changes.entities.push_back(
            {.entity = e,
             .new_table_index = _catalog.ensure_of(bitset),
             .ctors = std::move(ctors),
             .logical_attach_components = std::move(logical_attach_components),
             .logical_detach_components = std::move(logical_detach_components)});
    }

    _changing_entities.clear();
}

auto change_coalescer::insert_many_end(entity owner, const relation_end_meta& end, std::span<const entity> partners) -> void
{
    const auto loc = _entity_registry.locate(owner);
    if (loc != entity_location::invalid && _catalog.at(loc.table).components().test(end.rel_member))
    {
        ensure_many_end_change(owner, end).inserts.append_range(partners);
        return;
    }

    auto& changing = _changing_entities[owner];
    changing.attach_components.set_safe(end.rel_member);
    changing.attach_component_ctors.emplace_back(end.vtable.construct(_schema.component_meta_of(end.rel_member), partners));
}

auto change_coalescer::ensure_entity(entity entity) -> coalescing_entity&
{
    auto it = _changing_entities.find(entity);

    if (it == _changing_entities.end())
    {
        auto result = _changing_entities.insert(std::make_pair(entity, coalescing_entity{}));
        ANT_ASSERT(result.second, "failed to insert new coalescing_entity");
        it = result.first;
    }

    return it->second;
}

auto change_coalescer::ensure_many_end_change(entity owner, const relation_end_meta& end) -> coalesced_relation_many_end_change&
{
    auto& changes = _changes.relation_many_end_changes;
    auto it = std::ranges::find_if(changes, [&](const auto& change) {
        return change.owner == owner && change.rel_member == end.rel_member;
    });
    if (it != changes.end())
    {
        return *it;
    }

    auto& change = changes.emplace_back();
    change.owner = owner;
    change.rel_member = end.rel_member;
    change.update = end.vtable.replace;
    return change;
}

auto change_coalescer::is_being_destroyed(entity e) const noexcept -> bool
{
    return std::ranges::any_of(_changes.destroy_entities, [e](const auto& c) { return c.entity == e; });
}

auto change_coalescer::is_being_destroyed(entity first, entity second) const noexcept -> bool
{
    return std::ranges::any_of(_changes.destroy_entities, [first, second](const auto& c) { return c.entity == first || c.entity == second; });
}

} // namespace ant::detail
