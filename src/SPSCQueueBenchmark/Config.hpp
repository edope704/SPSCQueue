#include <cstddef>

namespace CONFIG {

int core1, core2{ -1 };

size_t decoupled_queue_size{ 1 << 25 };
size_t decoupled_iters{ 1 << 24 };
size_t bounded_queue_size;
size_t bounded_iters;

};  // namespace CONFIG