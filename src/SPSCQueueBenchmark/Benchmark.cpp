#include <pthread.h>
#include <rigtorp/SPSCQueue.h>

#include <algorithm>
#include <chrono>
#include <concepts>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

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
  std::atomic<bool> producer_ready{ false };
  std::atomic<bool> producer_done{ false };
  std::atomic<bool> start_bm{ false };

  auto prod = std::thread( [ & ]() {
    pin_thread( core1 );
    producer_ready.store( true, std::memory_order_release );
    while ( !start_bm.load( std::memory_order_acquire ) );

    producer();
    producer_done.store( true, std::memory_order_release );
  } );

  {
    using namespace std::chrono;

    pin_thread( core2 );
    while ( !producer_ready.load( std::memory_order_acquire ) );
    start_bm.store( true, std::memory_order_release );

    auto start = steady_clock::now();

    consumer();
    while ( !producer_done.load( std::memory_order_acquire ) );

    auto finish = steady_clock::now();

    prod.join();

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
                                   Consumer&& consumer, size_t prefill ) {
  auto run = [ & ]() {
    auto prod = [ prefill, iterations, &producer ]() {
      for ( size_t i{ prefill }; i < iterations + prefill; i++ ) {
        producer( i );
      }
    };

    auto cons = [ iterations, &consumer ]() {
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

  // warmup run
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
    auto prod = [ iterations, &producer ]() {
      for ( size_t i{ 0 }; i < iterations; i++ ) {
        producer( i );
      }
    };

    auto cons = [ iterations, &consumer ]() {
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

template <class T>
static T median( std::vector<T> values ) {
  if ( values.empty() ) {
    return T{};
  }
  std::sort( values.begin(), values.end() );
  const auto n = values.size();
  if ( n % 2 == 0 ) {
    return static_cast<T>( ( values[ n / 2 ] + values[ n / 2 - 1 ] ) / 2 );
  }
  return values[ n / 2 ];
}

struct QueueBenchmark {
    std::string name;
    std::function<float()> run_tp;
    std::function<float()> run_bounded_tp;
    std::function<size_t()> run_rtt;
    std::vector<float> tp_results{};
    std::vector<float> bounded_tp_results{};
    std::vector<size_t> rtt_results{};
};

int main( int argc, char** argv ) {
  if ( argc == 3 ) {
    CONFIG::core1 = std::stoi( argv[ 1 ] );
    CONFIG::core2 = std::stoi( argv[ 2 ] );
  }

  std::vector<QueueBenchmark> queues{
      {
          "edp::SPSCQueue",
          []() {
            edp::SPSCQueue<size_t> q( CONFIG::decoupled_queue_size );
            auto prod = [ & ]( size_t i ) { q.push( i ); };
            auto cons = [ & ]( size_t i ) {
              size_t ev;
              while ( !q.try_pop( ev ) );
              if ( ev != i ) {
                throw std::runtime_error( "Value popped different from expected value" );
              }
            };
            return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::decoupled_iters,
                                         prod, cons, CONFIG::decoupled_queue_size / 2 );
          },
          []() {
            edp::SPSCQueue<size_t> q( CONFIG::bounded_queue_size );
            auto prod = [ & ]( size_t i ) { q.push( i ); };
            auto cons = [ & ]( size_t i ) {
              size_t ev;
              while ( !q.try_pop( ev ) );
              if ( ev != i ) {
                throw std::runtime_error( "Value popped different from expected value" );
              }
            };
            return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::bounded_iters, prod,
                                         cons, CONFIG::bounded_queue_size / 2 );
          },
          []() {
            edp::SPSCQueue<size_t> q_prod( CONFIG::rtt_queue_size );
            edp::SPSCQueue<size_t> q_cons( CONFIG::rtt_queue_size );
            auto prod = [ & ]( size_t i ) {
              q_prod.push( i );
              size_t item;
              while ( !q_cons.try_pop( item ) );
            };
            auto cons = [ & ]() {
              size_t item;
              while ( !q_prod.try_pop( item ) );
              q_cons.push( item );
            };
            return benchmark_RTT_warm( CONFIG::core1, CONFIG::core2, CONFIG::rtt_iters, prod,
                                       cons );
          },
      },
      {
          "rigtorp::SPSCQueue",
          []() {
            rigtorp::SPSCQueue<size_t> q( CONFIG::decoupled_queue_size );
            auto prod = [ & ]( size_t i ) { q.push( i ); };
            auto cons = [ & ]( size_t i ) {
              size_t ev;
              while ( !q.try_pop( ev ) );
              if ( ev != i ) {
                throw std::runtime_error( "Value popped different from expected value" );
              }
            };
            return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::decoupled_iters,
                                         prod, cons, CONFIG::decoupled_queue_size / 2 );
          },
          []() {
            rigtorp::SPSCQueue<size_t> q( CONFIG::bounded_queue_size );
            auto prod = [ & ]( size_t i ) { q.push( i ); };
            auto cons = [ & ]( size_t i ) {
              size_t ev;
              while ( !q.try_pop( ev ) );
              if ( ev != i ) {
                throw std::runtime_error( "Value popped different from expected value" );
              }
            };
            return benchmark_throughput( CONFIG::core1, CONFIG::core2, CONFIG::bounded_iters, prod,
                                         cons, CONFIG::bounded_queue_size / 2 );
          },
          []() {
            rigtorp::SPSCQueue<size_t> q_prod( CONFIG::rtt_queue_size );
            rigtorp::SPSCQueue<size_t> q_cons( CONFIG::rtt_queue_size );
            auto prod = [ & ]( size_t i ) {
              q_prod.push( i );
              size_t item;
              while ( !q_cons.try_pop( item ) );
            };
            auto cons = [ & ]() {
              size_t item;
              while ( !q_prod.try_pop( item ) );
              q_cons.push( item );
            };
            return benchmark_RTT_warm( CONFIG::core1, CONFIG::core2, CONFIG::rtt_iters, prod,
                                       cons );
          },
      },
  };

  const auto num_queues = queues.size();
  // Throughput: CONFIG::runs_per_order times with each queue running first
  for ( size_t start{ 0 }; start < num_queues; start++ ) {
    for ( size_t run{ 0 }; run < CONFIG::runs_per_order; run++ ) {
      for ( size_t offset{ 0 }; offset < num_queues; offset++ ) {
        auto& q = queues[ ( start + offset ) % num_queues ];
        q.tp_results.push_back( q.run_tp() );
      }
    }
  }

  // Bounded throughput: CONFIG::runs_per_order times with each queue running first
  for ( size_t start{ 0 }; start < num_queues; start++ ) {
    for ( size_t run{ 0 }; run < CONFIG::runs_per_order; run++ ) {
      for ( size_t offset{ 0 }; offset < num_queues; offset++ ) {
        auto& q = queues[ ( start + offset ) % num_queues ];
        q.bounded_tp_results.push_back( q.run_bounded_tp() );
      }
    }
  }

  // RTT: CONFIG::runs_per_order times with each queue running first
  for ( size_t start{ 0 }; start < num_queues; start++ ) {
    for ( size_t run{ 0 }; run < CONFIG::runs_per_order; run++ ) {
      for ( size_t offset{ 0 }; offset < num_queues; offset++ ) {
        auto& q = queues[ ( start + offset ) % num_queues ];
        q.rtt_results.push_back( q.run_rtt() );
      }
    }
  }

  std::printf( "Throughput (Mops/s)\n" );
  for ( const auto& q : queues ) {
    std::printf( "%s: %f\n", q.name.c_str(), median( q.tp_results ) );
  }

  std::printf( "Bounded Throughput (Mops/s)\n" );
  for ( const auto& q : queues ) {
    std::printf( "%s: %f\n", q.name.c_str(), median( q.bounded_tp_results ) );
  }

  std::printf( "RTT (ns)\n" );
  for ( const auto& q : queues ) {
    std::printf( "%s: %zu\n", q.name.c_str(), median( q.rtt_results ) );
  }

  return 0;
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
