#pragma once

#include <ant/changeset.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>

namespace ant {

namespace detail {
class change_coalescer;
} // namespace detail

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

    template<typename Signature>
    [[nodiscard]] auto make_changeset(detail::entity_registry& entities) & noexcept -> changeset<Signature>;

private:
    friend class detail::change_coalescer;

    detail::change_accumulator _accumulator;
};

template<typename Signature>
auto batch::make_changeset(detail::entity_registry& entities) & noexcept -> changeset<Signature>
{
    return changeset<Signature>{_accumulator, entities};
}

} // namespace ant
