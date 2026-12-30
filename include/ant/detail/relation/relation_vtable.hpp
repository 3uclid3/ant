#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/relation_member.hpp>
#include <ant/detail/store/table.hpp>
#include <ant/relation_traits.hpp>

namespace ant::detail {

// Linear scans avoid hash allocations for short lists. In batch removal
// benchmarks, indexing paid off consistently on larger collections at 32 removals.
inline constexpr std::size_t relation_lookup_threshold = 32;

struct relation_end_vtable
{
    using construct_one_fn = component_construct (*)(const component_meta& meta, entity partner);
    using construct_many_fn = component_construct (*)(const component_meta& meta, vector<entity>&& partners);
    using read_fn = std::span<const entity> (*)(const table& source, std::size_t row);
    using replace_fn = void (*)(table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes);

    auto construct(const component_meta& meta, std::span<const entity> partners) const -> component_construct;

    construct_one_fn construct_one{};
    construct_many_fn construct_many{};
    read_fn read;
    replace_fn replace;
};

template<typename Relation, typename Role>
auto relation_end_vtable_of() -> relation_end_vtable;

inline auto relation_end_vtable::construct(const component_meta& meta, std::span<const entity> partners) const -> component_construct
{
    if (construct_one)
    {
        ANT_ASSERT(partners.size() == 1);
        return construct_one(meta, partners.front());
    }

    return construct_many(meta, vector<entity>(std::from_range, partners));
}

template<typename Relation, typename Role>
auto relation_end_vtable_of() -> relation_end_vtable
{
    using traits = relation_traits<Relation>;
    using opposite_end = traits::template opposite_end<Role>;

    if constexpr (opposite_end::cardinality == cardinality::one)
    {
        return relation_end_vtable{
            .construct_one = [](const component_meta& meta, entity partner) -> component_construct {
                return component_construct{
                    .fn = [partner](void* ptr) -> void {
                        new (ptr) relation_member<Relation, Role>{partner};
                    },
                    .meta = &meta};
            },
            .read = [](const table& source, std::size_t row) -> std::span<const entity> {
                return std::span{&source.at<relation_member<Relation, Role>>(row).related, 1};
            },
            .replace = [](table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity>) -> void {
                ANT_ASSERT(inserts.size() == 1, "only 'insert' is supported for cardinality::one");
                auto& member = target.at<relation_member<Relation, Role>>(row);
                member.related = inserts[0];
            },
        };
    }
    else
    {
        return relation_end_vtable{
            .construct_many = [](const component_meta& meta, vector<entity>&& partners) -> component_construct {
                return component_construct{
                    .fn = [related = std::move(partners)](void* ptr) mutable -> void {
                        new (ptr) relation_member<Relation, Role>{std::move(related)};
                    },
                    .meta = &meta};
            },
            .read = [](const table& source, std::size_t row) -> std::span<const entity> {
                return source.at<relation_member<Relation, Role>>(row).related;
            },
            .replace = [](table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes) -> void {
                auto& member = target.at<relation_member<Relation, Role>>(row);
                if (removes.size() >= relation_lookup_threshold)
                {
                    const unordered_set<entity> removed(removes.begin(), removes.end(), removes.size());
                    std::erase_if(member.related, [&removed](entity e) { return removed.contains(e); });
                }
                else if (!removes.empty())
                {
                    std::erase_if(member.related, [removes](entity e) { return std::ranges::contains(removes, e); });
                }
                member.related.append_range(inserts);
            },
        };
    }
}

} // namespace ant::detail
