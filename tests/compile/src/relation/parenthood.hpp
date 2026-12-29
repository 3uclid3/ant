#pragma once

#include <ant/detail/relation/rel_member.hpp>
#include <ant/rel.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};

using parent_member = detail::rel_member<parenthood, parent>;
using child_member = detail::rel_member<parenthood, child>;

}} // namespace ant
