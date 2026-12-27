#include <cstddef>

namespace CONFIG {

int core1, core2{ -1 };

constexpr size_t decoupled_queue_size{ 1 << 25 };
size_t decoupled_iters{ 1 << 24 };
constexpr size_t bounded_queue_size{ 1 << 12 };
size_t bounded_iters{ 1 << 24 };
constexpr size_t rtt_queue_size{ 1 << 20 };
size_t rtt_iters{ 1 << 20 };
size_t runs_per_order{ 5 };

};  // namespace CONFIG