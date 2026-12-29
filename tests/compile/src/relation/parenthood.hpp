#pragma once

#include <ant/rel.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};

}} // namespace ant
