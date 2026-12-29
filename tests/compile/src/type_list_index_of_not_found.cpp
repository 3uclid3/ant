// expected-error: type_list_index_of: type not found in type_list

#include <ant/type_list.hpp>

namespace ant {
namespace {

static_assert(type_list_index_of_v<short, type_list<int, float, double>> == 0);

}} // namespace ant
