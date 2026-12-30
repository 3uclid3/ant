#include <type_traits>

#include <ant/detail/relation/relation_vtable.hpp>

namespace ant::detail {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};

static_assert(std::is_same_v<decltype(relation_member<parenthood, parent>::related), vector<entity>>);
static_assert(std::is_same_v<decltype(relation_member<parenthood, child>::related), entity>);

template auto relation_end_vtable_of<parenthood, parent>() -> relation_end_vtable;
template auto relation_end_vtable_of<parenthood, child>() -> relation_end_vtable;

} // namespace ant::detail
