#pragma once

#include <utility>

#include <ant/changeset_fwd.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/entity.hpp>
#include <ant/rel_traits.hpp>
#include <ant/signature/changeset_signature_traits.hpp>

namespace ant {

namespace detail {
template<typename Signature>
class system_arguments;
} // namespace detail

// every change except create is asynchronous
template<typename Signature>
class changeset final
{
    changeset(detail::change_accumulator& accumulator, detail::entity_registry& entity_registry) noexcept;

public:
    using signature_traits = changeset_signature_traits<Signature>;
    using signature = typename signature_traits::signature;

    [[nodiscard]] auto create() -> entity
    requires(signature_traits::can_create);

    auto destroy(entity e) -> void
    requires(signature_traits::can_destroy);

    template<typename Component, typename... Args>
    auto attach(entity e, Args&&... args) -> void
    requires(signature_traits::template can_attach<Component>);

    template<typename Component>
    auto detach(entity e) -> void
    requires(signature_traits::template can_detach<Component>);

    template<typename Rel, typename FirstRole, typename SecondRole>
    auto link(entity first, entity second) -> void
    requires(signature_traits::template can_link<Rel> && detail::relation_role_pair<Rel, FirstRole, SecondRole>);

    template<typename Rel, typename FirstRole, typename SecondRole>
    auto link(entity, entity) -> void
    requires(signature_traits::template can_link<Rel> && !detail::relation_role_pair<Rel, FirstRole, SecondRole>)
    = delete ("expected both distinct roles of the relationship");

    template<typename Rel, typename FirstRole, typename SecondRole>
    auto unlink(entity first, entity second) -> void
    requires(signature_traits::template can_unlink<Rel> && detail::relation_role_pair<Rel, FirstRole, SecondRole>);

    template<typename Rel, typename FirstRole, typename SecondRole>
    auto unlink(entity, entity) -> void
    requires(signature_traits::template can_unlink<Rel> && !detail::relation_role_pair<Rel, FirstRole, SecondRole>)
    = delete ("expected both distinct roles of the relationship");

    template<typename Component, typename... Args>
    auto set_env(Args&&... args) -> void
    requires(signature_traits::template can_set_env<Component>);

    template<typename Component>
    auto unset_env() -> void
    requires(signature_traits::template can_unset_env<Component>);

private:
    template<typename...>
    friend class basic_binding;

    template<typename>
    friend class detail::system_arguments;

    detail::change_accumulator* _accumulator{nullptr};
    detail::entity_registry* _entity_registry{nullptr};
};

template<typename Signature>
changeset<Signature>::changeset(detail::change_accumulator& accumulator, detail::entity_registry& entity_registry) noexcept
    : _accumulator{&accumulator}
    , _entity_registry{&entity_registry}
{}

template<typename Signature>
auto changeset<Signature>::create() -> entity
requires(signature_traits::can_create)
{
    return _entity_registry->create();
}

template<typename Signature>
auto changeset<Signature>::destroy(entity e) -> void
requires(signature_traits::can_destroy)
{
    _accumulator->emplace_destroy(e);
}

template<typename Signature>
template<typename Component, typename... Args>
auto changeset<Signature>::attach(entity e, Args&&... args) -> void
requires(signature_traits::template can_attach<Component>)
{
    _accumulator->emplace_attach<Component>(e, std::forward<Args>(args)...);
}

template<typename Signature>
template<typename Component>
auto changeset<Signature>::detach(entity e) -> void
requires(signature_traits::template can_detach<Component>)
{
    _accumulator->emplace_detach<Component>(e);
}

template<typename Signature>
template<typename Rel, typename FirstRole, typename SecondRole>
auto changeset<Signature>::link(entity first, entity second) -> void
requires(signature_traits::template can_link<Rel> && detail::relation_role_pair<Rel, FirstRole, SecondRole>)
{
    _accumulator->emplace_link<Rel, FirstRole, SecondRole>(first, second);
}

template<typename Signature>
template<typename Rel, typename FirstRole, typename SecondRole>
auto changeset<Signature>::unlink(entity first, entity second) -> void
requires(signature_traits::template can_unlink<Rel> && detail::relation_role_pair<Rel, FirstRole, SecondRole>)
{
    _accumulator->emplace_unlink<Rel, FirstRole, SecondRole>(first, second);
}

template<typename Signature>
template<typename Component, typename... Args>
auto changeset<Signature>::set_env(Args&&... args) -> void
requires(signature_traits::template can_set_env<Component>)
{
    _accumulator->emplace_set<Component>(std::forward<Args>(args)...);
}

template<typename Signature>
template<typename Component>
auto changeset<Signature>::unset_env() -> void
requires(signature_traits::template can_unset_env<Component>)
{
    _accumulator->emplace_unset<Component>();
}

} // namespace ant
