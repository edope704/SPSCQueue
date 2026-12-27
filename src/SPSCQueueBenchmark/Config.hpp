#include <cstddef>

namespace CONFIG {

int core1{ -1 };
int core2{ -1 };

size_t decoupled_queue_size{ 1 << 20 };
size_t decoupled_iters{ 1 << 19 };
size_t bounded_queue_size{ 1 << 12 };
size_t bounded_iters{ 1 << 24 };
size_t rtt_queue_size{ 1 << 10 };
size_t rtt_iters{ 1 << 20 };
size_t runs_per_order{ 4 };

};  // namespace CONFIG