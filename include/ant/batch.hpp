#pragma once

#include <ant/detail/changeset/change_accumulator.hpp>

namespace ant {

namespace detail {
struct store;
} // namespace detail

class batch final
{
public:
    batch(const batch&) = delete;
    auto operator=(const batch&) -> batch& = delete;

    batch(batch&& other) noexcept;
    auto operator=(batch&&) -> batch& = delete;

private:
    friend class database;
    friend struct detail::store;

    template<typename...>
    friend class basic_binding;

    explicit batch(const schema& owner) noexcept;

    detail::change_accumulator _accumulator;
};

} // namespace ant
