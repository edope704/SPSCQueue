#include <iostream>
#include <random>
#include <thread>

#include "SPSCQueue.hpp"

edp::SPSCQueue<int> queue{ 10 };

void producer() {
  while ( true ) {
    auto item = std::rand();
    std::printf( "Prod: item produced, emplacing item in the queue...\n" );
    if ( queue.is_full() ) {
      std::printf( "Prod: queue is full. Waiting for item to be consumed...\n" );
    }
    queue.emplace( item );
    std::printf( "Prod: item emplaced. Sleeping for 500ms\n" );
    std::this_thread::sleep_for( std::chrono::milliseconds( 500 ) );
  }
}

void consumer() {
  while ( true ) {
    std::printf( "Cons: consuming item...\n" );
    if ( !queue.front() )
      return;  // std::printf( "Cons: queue empty. Waiting for item to be produced...\n" );
    while ( !queue.front() );
    queue.pop();
    std::printf( "Cons: item consumed. Sleeping for 250ms\n" );
    std::this_thread::sleep_for( std::chrono::milliseconds( 250 ) );
  }
}

int main() {
  std::jthread producer_thread( producer );

  while ( !queue.is_full() );

  std::jthread consumer_thread( consumer );

  return 0;
}