#pragma once

#include <memory>
#include <type_traits>

#include <ant/reflection/detail/descriptor.hpp>
#include <ant/reflection/field.hpp>
#include <ant/reflection/type.hpp>

namespace ant::reflection {

class const_value_ref
{
public:
    template<typename T>
    requires(!std::is_same_v<std::remove_cv_t<T>, const_value_ref> && !std::is_volatile_v<T>)
    explicit constexpr const_value_ref(T& value) noexcept;

    [[nodiscard]] constexpr auto type() const noexcept -> const reflection::type&;

    template<typename T>
    [[nodiscard]] constexpr auto try_as() const noexcept -> const T*;

private:
    const reflection::type* _type;
    const void* _value;
};

template<typename T>
requires(!std::is_same_v<std::remove_cv_t<T>, const_value_ref> && !std::is_volatile_v<T>)
constexpr const_value_ref::const_value_ref(T& value) noexcept
    : _type(&detail::descriptor<std::remove_cv_t<T>>), _value(std::addressof(value))
{}

constexpr auto const_value_ref::type() const noexcept -> const reflection::type&
{
    return *_type;
}

template<typename T>
constexpr auto const_value_ref::try_as() const noexcept -> const T*
{
    return _type == &detail::descriptor<std::remove_cv_t<T>> ? static_cast<const T*>(_value) : nullptr;
}

// Reading a field by value requires a complete const_value_ref.
constexpr auto field::read(const_value_ref parent) const -> const_value_ref
{
    return _read(parent);
}

} // namespace ant::reflection
