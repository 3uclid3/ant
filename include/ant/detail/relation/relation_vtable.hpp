#pragma once

#include <algorithm>
#include <span>
#include <utility>

#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/relation/rel_member.hpp>
#include <ant/detail/store/table.hpp>
#include <ant/detail/type_traits/rel_traits_impl.hpp>

namespace ant::detail {

struct relation_end_vtable
{
    using construct_rel_member_fn = component_construct (*)(const component_meta& meta, std::span<const entity> entities);
    using read_fn = std::span<const entity> (*)(const table& source, std::size_t row);
    using replace_fn = void (*)(table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes);

    construct_rel_member_fn construct;
    read_fn read;
    replace_fn replace;
};

template<typename Rel, typename Role>
auto relation_end_vtable_of() -> relation_end_vtable;

template<typename Rel, typename Role>
auto relation_end_vtable_of() -> relation_end_vtable
{
    using traits = rel_traits<Rel>;
    using opposite_end = traits::template opposite_end<Role>;

    if constexpr (opposite_end::cardinality == cardinality::one)
    {
        return relation_end_vtable{
            .construct = [](const component_meta& meta, std::span<const entity> entities) -> component_construct {
                return component_construct{
                    .fn = [partner = entities[0]](void* ptr) -> void {
                        new (ptr) rel_member<Rel, Role>{partner};
                    },
                    .meta = &meta};
            },
            .read = [](const table& source, std::size_t row) -> std::span<const entity> {
                return std::span{&source.at<rel_member<Rel, Role>>(row).related, 1};
            },
            .replace = [](table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity>) -> void {
                ANT_ASSERT(inserts.size() == 1, "only 'insert' is supported for cardinality::one");
                auto& member = target.at<rel_member<Rel, Role>>(row);
                member.related = inserts[0];
            },
        };
    }
    else
    {
        return relation_end_vtable{
            .construct = [](const component_meta& meta, std::span<const entity> entities) -> component_construct {
                // TODO Review this vector
                return component_construct{
                    .fn = [related = vector<entity>(std::from_range, entities)](void* ptr) mutable -> void {
                        new (ptr) rel_member<Rel, Role>{std::move(related)};
                    },
                    .meta = &meta};
            },
            .read = [](const table& source, std::size_t row) -> std::span<const entity> {
                return source.at<rel_member<Rel, Role>>(row).related;
            },
            .replace = [](table& target, std::size_t row, std::span<const entity> inserts, std::span<const entity> removes) -> void {
                auto& member = target.at<rel_member<Rel, Role>>(row);
                std::erase_if(member.related, [removes](entity e) { return std::ranges::contains(removes, e); });
                member.related.append_range(inserts);
            },
        };
    }
}

} // namespace ant::detail
