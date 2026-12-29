#include <type_traits>

#include <ant/schema.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};
struct derived : relationship
{};

static_assert(detail::is_rel_v<derived>);
static_assert(std::is_same_v<rel_traits<derived>::base, rel_traits<relationship>::base>);

[[maybe_unused]] auto test(schema::builder& builder) -> void;

auto test(schema::builder& builder) -> void
{
    builder.define<relationship>().define<derived>();
}

}} // namespace ant
