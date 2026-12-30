#include <ant/reflection/schema_extension.hpp>

namespace ant::reflection {

schema_extension::schema_extension(registry& output) noexcept
    : _registry(output)
{}

} // namespace ant::reflection
