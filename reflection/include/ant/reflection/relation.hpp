#pragma once

#include <span>
#include <string_view>

#include <ant/entity.hpp>
#include <ant/rel.hpp>
#include <ant/relation/relation_end.hpp>
#include <ant/relation/relation_index.hpp>

namespace ant { class inspector; }

namespace ant::reflection {

namespace detail { struct relation_vtable; }

class relation
{
public:
    struct endpoint
    {
        std::string_view name;
        ant::cardinality cardinality;
    };

    [[nodiscard]] auto index() const noexcept -> relation_index;
    [[nodiscard]] auto name() const noexcept -> std::string_view;
    [[nodiscard]] auto end(relation_end role) const noexcept -> const endpoint&;
    [[nodiscard]] auto read(const inspector& inspect, entity e, relation_end role) const noexcept -> std::span<const entity>;

private:
    explicit relation(const detail::relation_vtable& vtable) noexcept;

    const detail::relation_vtable* _vtable;

    friend class schema_extension;
};

} // namespace ant::reflection
