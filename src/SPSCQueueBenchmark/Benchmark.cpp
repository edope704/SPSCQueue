#include <pthread.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <thread>

// Ignore compile flags
#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Winterference-size"
#pragma GCC diagnostic ignored "-Wshadow"
#endif

#include "Config.hpp"
#include "SPSCQueue.hpp"

/*
 * Pins pthread_self() to core reducing scheduler variability
 */
static void pin_thread( int64_t core ) {
  if ( core < 0 ) {
    return;
  }
  cpu_set_t cpuset;
  CPU_ZERO( &cpuset );
  CPU_SET( core, &cpuset );

  const auto err = pthread_setaffinity_np( pthread_self(), sizeof( cpu_set_t ), &cpuset );
  if ( err != 0 ) {
    std::cerr << "pthread_set_affinity_np: " << std::strerror( err ) << std::endl;
    std::exit( EXIT_FAILURE );
  }
}

/*
 * Runs consumer and produced synced.
 * For a better comparison, pin the two threads to a core different from the main thread
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return Time needed for completion, in nanoseconds
 */
template <class Producer, class Consumer>
static size_t run_synced( int core1, int core2, Producer&& producer, Consumer&& consumer ) {
  std::atomic<bool> consumer_ready{ false };
  std::atomic<bool> producer_ready{ false };
  std::atomic<bool> start_bm{ false };

  auto prod = std::thread( [ & ]() {
    pin_thread( core1 );
    producer_ready.store( true, std::memory_order_release );
    while ( !start_bm.load( std::memory_order_acquire ) );

    producer();
  } );

  auto cons = std::thread( [ & ]() {
    pin_thread( core2 );
    consumer_ready.store( true, std::memory_order_release );
    while ( !start_bm.load( std::memory_order_acquire ) );

    consumer();
  } );

  {
    using namespace std::chrono;

    while ( !producer_ready.load( std::memory_order_acquire ) ||
            !consumer_ready.load( std::memory_order_acquire ) );

    auto start = steady_clock::now();

    start_bm.store( true, std::memory_order_release );
    prod.join();
    cons.join();

    auto finish = steady_clock::now();
    return duration_cast<nanoseconds>( finish - start ).count();
  }
}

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
                                    Consumer&& consumer ) {
  return 0;
}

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
                                  Consumer&& consumer ) {
  return 0;
}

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
                                  Consumer&& consumer ) {
  return 0;
}

int main() { return 0; }

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
