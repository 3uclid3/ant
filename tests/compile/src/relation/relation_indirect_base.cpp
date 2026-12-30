#include <type_traits>

#include <ant/concepts.hpp>
#include <ant/relation_traits.hpp>
#include <ant/schema.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};
struct derived : relationship
{};

struct position
{};

static_assert(ant::component<position>);
static_assert(!ant::relation<position>);
static_assert(!ant::relation<rel<one<parent>, many<child>>>);
static_assert(ant::relation<relationship>);
static_assert(!ant::component<relationship>);
static_assert(ant::relation<derived>);
static_assert(ant::relation<const derived&>);
static_assert(!ant::component<const derived&>);
static_assert(std::is_same_v<relation_traits<derived>::base, relation_traits<relationship>::base>);

[[maybe_unused]] auto test(schema::builder& builder) -> void;

auto test(schema::builder& builder) -> void
{
    builder.define<relationship>().define<derived>();
}

}} // namespace ant
