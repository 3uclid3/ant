// expected-error: type_list_drop: count exceeds type_list size

#include <ant/type_list.hpp>

namespace ant {
namespace {

using result = type_list_drop_t<4, type_list<int, float, double>>;

}} // namespace ant
