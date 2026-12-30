#pragma once

#include <ant/detail/changeset/change_accumulator.hpp>

namespace ant {

class batch final
{
public:
    explicit batch(const ant::schema& owner) noexcept;
    batch(const ant::schema&&) = delete;

    batch(const batch&) = delete;
    auto operator=(const batch&) -> batch& = delete;

    batch(batch&& other) noexcept;
    auto operator=(batch&&) -> batch& = delete;

    [[nodiscard]] auto schema() const noexcept -> const ant::schema&;

private:
    friend class database;

    template<typename...>
    friend class basic_binding;

    detail::change_accumulator _accumulator;
};

} // namespace ant
