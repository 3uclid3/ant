#pragma once

#include <ant/detail/core/assert.hpp>
#include <ant/detail/query/query_cursor.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/detail/relation/relation_member.hpp>
#include <ant/signature/query_join_signature_traits.hpp>
#include <ant/signature/query_signature_traits.hpp>
#include <ant/type_list.hpp>

namespace ant::detail {

template<typename Signature>
auto matches_query(const query_cursor& cursor, query_layout_view<Signature> layout) -> bool;

template<typename Signature>
auto matches_query(const query_cursor& cursor, query_layout_view<Signature> layout) -> bool
{
    ANT_ASSERT(cursor.is_valid());

    using signature_traits = query_signature_traits<Signature>;

    return [&]<typename... Joins>(type_list<Joins...>) {
        return ([&] {
            using traits = query_join_signature_traits<Joins>;
            using member_type = typename query_join_member<Joins>::type;
            const auto& member = cursor.table().template at<member_type>(cursor.row_index(), layout.template column<member_type>(cursor.table_index()));
            const auto child_layout = layout.template sublayout<typename traits::relation, typename traits::role>();
            const auto tables = child_layout.tables();

            const auto matches_entity = [&](entity related) {
                const auto related_cursor = query_cursor{tables, related};
                return related_cursor.is_valid() && matches_query(related_cursor, child_layout);
            };

            if constexpr (relation_traits<typename traits::relation>::template end<typename traits::role>::cardinality == cardinality::one)
            {
                return matches_entity(member.related);
            }
            else
            {
                for (entity related : member.related)
                {
                    if (matches_entity(related))
                    {
                        return true;
                    }
                }
                return false;
            }
        }() && ...);
    }(typename signature_traits::joined{});
}

} // namespace ant::detail
