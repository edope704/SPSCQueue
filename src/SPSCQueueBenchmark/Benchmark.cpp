#include <pthread.h>
#include <rigtorp/SPSCQueue.h>

#include <chrono>
#include <concepts>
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
 * @param producer Producer thread
 * @param consumer Consumer thread
 * @param Core1 Core to pin producer thread
 * @param Core2 Core to pin consumer thread
 * @return Time needed for completion, in nanoseconds
 */
template <class Producer, class Consumer>
  requires std::invocable<Producer> && std::invocable<Consumer>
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

  {
    using namespace std::chrono;

    pin_thread( core2 );
    while ( !producer_ready.load( std::memory_order_acquire ) );
    start_bm.store( true, std::memory_order_release );

    auto start = steady_clock::now();

    consumer();
    prod.join();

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
  requires std::invocable<Producer, size_t> && std::invocable<Consumer, size_t>
static float benchmark_throughput( int core1, int core2, size_t iterations, Producer&& producer,
                                   Consumer&& consumer ) {
  constexpr size_t prefill{ 1 << 16 };

  auto run = [ & ]() {
    auto prod = [ & ]() {
      for ( size_t i{ prefill }; i < iterations + prefill; i++ ) {
        producer( i );
      }
    };

    auto cons = [ & ]() {
      for ( size_t i{ 0 }; i < iterations; i++ ) {
        consumer( i );
      }
    };

    // Prefill the queue
    for ( size_t i{ 0 }; i < prefill; i++ ) {
      producer( i );
    }

    // Run the benchmark
    auto bm = run_synced( core1, core2, prod, cons );

    // consume the prefilled items
    for ( size_t i{ iterations }; i < iterations + prefill; i++ ) {
      consumer( i );
    }
    return bm;
  };

  run();
  return ( iterations ) * 1000.0f / run();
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
  auto run = [ & ]() {
    auto prod = [ & ]() {
      for ( size_t i{ 0 }; i < iterations; i++ ) {
        producer( i );
      }
    };

    auto cons = [ & ]() {
      for ( size_t i{ 0 }; i < iterations; i++ ) {
        consumer();
      }
    };

    return run_synced( core1, core2, prod, cons );
  };

  // Warmup run
  run();
  return run() / iterations;
}

int main() {
  CONFIG::core1 = 1;
  CONFIG::core2 = 2;

  // Run througput benchmark
  auto edp_tp_res = []() {
    edp::SPSCQueue<size_t> q( CONFIG::decoupled_queue_size );
    auto prod = [ & ]( size_t i ) { q.push( i ); };
    auto cons = [ & ]( size_t i ) {
      size_t ev;
      while ( !q.try_pop( ev ) );
      if ( ev != i ) {
        std::string err( "Value popped different from expected value" );
        throw std::runtime_error( err );
      }
    };
    return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::decoupled_iters, prod,
                                 cons );
  }();

  auto edp_rtt_res = []() {
    edp::SPSCQueue<size_t> q_prod( CONFIG::rtt_queue_size );
    edp::SPSCQueue<size_t> q_cons( CONFIG::rtt_queue_size );

    auto prod = [ & ]( size_t i ) {
      // push into q_prod
      q_prod.push( i );
      // read back from q_cons
      size_t item;
      while ( !q_cons.try_pop( item ) );
    };

    auto cons = [ & ]() {
      // read from q_prod
      size_t item;
      while ( !q_prod.try_pop( item ) );
      // push back into q_cons
      q_cons.push( item );
    };

    return benchmark_RTT_warm( CONFIG::core1, CONFIG::core2, CONFIG::rtt_iters, prod, cons );
  }();

  auto rigtorp_tp_res = []() {
    rigtorp::SPSCQueue<size_t> q( CONFIG::decoupled_queue_size );
    auto prod = [ & ]( size_t i ) { q.push( i ); };
    auto cons = [ & ]( size_t i ) {
      size_t ev;
      while ( !q.try_pop( ev ) );
      if ( ev != i ) {
        std::string err( "Value popped different from expected value" );
        throw std::runtime_error( err );
      }
    };
    return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::decoupled_iters, prod,
                                 cons );
  }();

  auto rigtorp_rtt_res = []() {
    rigtorp::SPSCQueue<size_t> q_prod( CONFIG::rtt_queue_size );
    rigtorp::SPSCQueue<size_t> q_cons( CONFIG::rtt_queue_size );

    auto prod = [ & ]( size_t i ) {
      // push into q_prod
      q_prod.push( i );
      // read back from q_cons
      size_t item;
      while ( !q_cons.try_pop( item ) );
    };

    auto cons = [ & ]() {
      // read from q_prod
      size_t item;
      while ( !q_prod.try_pop( item ) );
      // push back into q_cons
      q_cons.push( item );
    };

    return benchmark_RTT_warm( CONFIG::core1, CONFIG::core2, CONFIG::rtt_iters, prod, cons );
  }();

  std::printf( "Throguhput (Mops/s)\nedp::SPSCQueue: %f\nrigtorp::SPSCQueue: %f\n", edp_tp_res,
               rigtorp_tp_res );
  std::printf( "RTT (ns)\nedp::SPSCQueue: %zu\nrigtorp::SPSCQueue: %zu\n", edp_rtt_res,
               rigtorp_rtt_res );
  return 0;
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
