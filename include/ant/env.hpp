#pragma once

#include <ant/detail/store/env_registry.hpp>
#include <ant/env_fwd.hpp>
#include <ant/signature/env_signature_traits.hpp>

namespace ant {
namespace detail {
template<typename>
class system_arguments;
} // namespace detail

template<typename Signature>
class env final
{
public:
    using signature_traits = env_signature_traits<Signature>;
    using signature = typename signature_traits::signature;

    env(const env&) = delete;
    auto operator=(const env&) -> env& = delete;

    env(env&&) noexcept = default;
    auto operator=(env&&) noexcept -> env& = default;

    template<typename T>
    requires(signature_traits::template is_required<T> || signature_traits::template is_required<const T>)
    auto get() const noexcept -> const T&
    {
        const T* ptr = _env->template get<T>();
        ANT_ASSERT(ptr != nullptr, "Component not set in env");
        return *ptr;
    }

    template<typename T>
    requires(signature_traits::template is_required<T>)
    auto get() noexcept -> T&
    {
        T* ptr = _env->template get<T>();
        ANT_ASSERT(ptr != nullptr, "Component not set in env");
        return *ptr;
    }

    template<typename T>
    requires(signature_traits::template is_optional<T> || signature_traits::template is_optional<const T>)
    auto get() const noexcept -> const T*
    {
        return _env->template get<T>();
    }

    template<typename T>
    requires(signature_traits::template is_optional<T>)
    auto get() noexcept -> T*
    {
        return _env->template get<T>();
    }

    template<typename T>
    requires(signature_traits::template is_optional<T> || signature_traits::template is_optional<const T>)
    auto has() const noexcept -> bool
    {
        return _env->template has<T>();
    }

private:
    template<typename>
    friend class detail::system_arguments;

    explicit env(detail::env_registry& registry) noexcept;

    detail::env_registry* _env{nullptr};
};

template<typename Signature>
env<Signature>::env(detail::env_registry& registry) noexcept
    : _env{&registry}
{
}

} // namespace ant
