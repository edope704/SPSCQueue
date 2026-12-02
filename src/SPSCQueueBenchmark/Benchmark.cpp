#include <vector>

#include "Config.hpp"
#include "SPSCQueue.hpp"

// Ignore compile flags
#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic pop
#endif

/*
 * Pins pthread_self() to core
 */
static void pin_thread( int core ) {}

/*
 * Runs consumer and produced synced
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return Time needed for completion, in nanoseconds
 */
template <class Producer, class Consumer>
static size_t run_synced( int core1, int core2, Producer&& producer, Consumer&& consumer ) {}

/*
 * Benchmarks throughput by producing and consuming a big amount of data
 * @param iterations The number of items to be produced/consumed
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return Throughput in MOps/s
 */
template <class Producer, class Consumer>
static size_t benchmark_throughput( int core1, int core2, size_t iterations, Producer&& producer,
                                    Consumer&& consumer ) {}

/*
 * Measures avarage RTT on warm cache condition
 * @param iterations The number of items to be produced/consumed
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return RTT in nanoseconds
 */
template <class Producer, class Consumer>
static size_t benchmark_RTT_warm( int core1, int core2, size_t iterations, Producer&& producer,
                                  Consumer&& consumer ) {}

/*
 * Measures avarage RTT on warm cache condition
 * @param iterations The number of items to be produced/consumed
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return RTT in nanoseconds
 */
template <class Producer, class Consumer>
static size_t benchmark_RTT_cold( int core1, int core2, size_t iterations, Producer&& producer,
                                  Consumer&& consumer ) {}

int main() { return 0; }