#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>

// Ignore compiler warnings
#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Winterference-size"
#endif

#include "SPSCQueue.hpp"

int main() {
  constexpr size_t k_queue_capacity = ( 1 << 8 );
  constexpr size_t k_num_elements = 50'000'000;

  std::printf( "Starting SPSCQueue LockFreeTest (Option 1: Monotonic Sequential Stream)...\n" );
  std::printf( "Queue capacity: %zu\n", k_queue_capacity );
  std::printf( "Total items:    %zu\n", k_num_elements );

  edp::SPSCQueue<size_t> queue( k_queue_capacity );

  std::atomic<bool> failed{ false };
  size_t last_received{ 0 };
  size_t expected_on_failure{ 0 };

  const auto start_time = std::chrono::steady_clock::now();

  // Producer thread: sequentially produces 0, 1, 2, ..., N - 1
  std::jthread producer( [ & ]() {
    for ( size_t i = 0; i < k_num_elements; ++i ) {
      queue.push( i );
    }
  } );

  // Consumer thread: verifies that items are received strictly in order without loss/corruption
  std::jthread consumer( [ & ]() {
    for ( size_t expected = 0; expected < k_num_elements; ++expected ) {
      size_t value = 0;
      while ( !queue.try_pop( value ) ) {
        // #if defined(__x86_64__) || defined(_M_X64)
        // __builtin_ia32_pause();
        // #endif
      }

      if ( value != expected ) {
        last_received = value;
        expected_on_failure = expected;
        failed.store( true, std::memory_order_relaxed );
        break;
      }
    }
  } );

  producer.join();
  consumer.join();

  const auto end_time = std::chrono::steady_clock::now();
  const auto elapsed_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>( end_time - start_time ).count();

  if ( failed.load() ) {
    std::fprintf( stderr,
                  "\n[FAIL] Race condition / data corruption detected!\n"
                  "       Expected value: %zu\n"
                  "       Received value: %zu\n",
                  expected_on_failure, last_received );
    return 1;
  }

  if ( !queue.is_empty() ) {
    std::fprintf( stderr, "\n[FAIL] Queue should be empty, but count() is %zu\n", queue.count() );
    return 1;
  }

  const double seconds = elapsed_ms / 1000.0;
  const double ops_per_sec =
      ( seconds > 0.0 ) ? ( static_cast<double>( k_num_elements ) / seconds ) : 0.0;

  std::printf( "\n[PASS] All %zu items transferred with no race conditions or lost data.\n",
               k_num_elements );
  std::printf( "Time elapsed: %ld ms (%.2f Mops/sec)\n", elapsed_ms, ops_per_sec / 1'000'000.0 );

  return 0;
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
