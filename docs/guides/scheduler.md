# Scheduler

The optional `ant::scheduler` extension links `ant::ant` transitively.
To enable it, replace the final two calls in the
[FetchContent setup](../../README.md#fetchcontent) with the lines below.

```cmake
set(ANT_BUILD_SCHEDULER ON)
FetchContent_MakeAvailable(ant)

target_link_libraries(your_target PRIVATE ant::scheduler)
```

```cpp
#include <ant/scheduler.hpp>
```

Use `scheduler::stage` to obtain a stage handle and `stage_handle::add` to
obtain a system handle. Both borrow the issuing scheduler. Keep the database
alive while using the scheduler and discard existing handles before moving
or destroying the scheduler.

`system_handle::after` accepts only systems in the same stage of the same
schedule and scheduler. A mismatch triggers an assertion when enabled and
leaves the dependency graph unchanged.
