#pragma once

#include <ant/batch.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/detail/store/env_registry.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

struct store
{
    store(ant::schema&& s) noexcept;

    store(const store&) = delete;
    auto operator=(const store&) -> store& = delete;

    store(store&&) = delete;
    auto operator=(store&&) -> store& = delete;

    [[nodiscard]] auto make_batch() & noexcept -> batch;

    ant::schema schema;
    ant::detail::env_registry envs{schema};
    ant::detail::entity_registry entities;
    ant::detail::catalog catalog{schema};
};

inline store::store(ant::schema&& s) noexcept
    : schema(std::move(s))
{
}

inline auto store::make_batch() & noexcept -> batch
{
    return batch{schema};
}

} // namespace ant::detail
