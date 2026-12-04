#include <gtest/gtest.h>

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

#define DEFAULT_TEST_CAPACITY 5

namespace edp {

// Friend struct for white-box testing
template <class V>
struct SPSCQueueTester {
    explicit SPSCQueueTester( const SPSCQueue<V>* queue ) : slots_( queue->slots_ ) {}
    V* slots_;
};

}  // namespace edp

TEST( FunctionalityTest, ANewQueueIsEmpty ) {
  edp::SPSCQueue<int> q( DEFAULT_TEST_CAPACITY );

  ASSERT_EQ( q.capacity(), DEFAULT_TEST_CAPACITY );
  ASSERT_EQ( q.count(), 0 );
  ASSERT_EQ( q.is_empty(), true );
  ASSERT_EQ( q.front(), nullptr );
}

TEST( FunctionalityTest, PushUntilFull ) {
  edp::SPSCQueue<int> q( DEFAULT_TEST_CAPACITY );
  edp::SPSCQueueTester<int> q_tester( &q );

  // fill q
  auto i{ 0u };
  while ( q.try_push( i ) ) {
    i++;
  }

  ASSERT_EQ( q.count(), DEFAULT_TEST_CAPACITY );
  ASSERT_EQ( q.is_full(), true );
  ASSERT_EQ( q.try_push( i ), false );
  ASSERT_NE( q.front(), nullptr );

  // check if items where correctly pushed
  for ( auto j{ 0u }; j < DEFAULT_TEST_CAPACITY; j++ ) {
    ASSERT_EQ( q_tester.slots_[ j ], j );
  }
}

TEST( FunctionalityTest, PopUntilEmpty ) {
  edp::SPSCQueue<int> q( DEFAULT_TEST_CAPACITY );

  // fill q
  auto i{ 0u };
  while ( q.try_push( i ) ) {
    i++;
  }

  // empty queue while checking popped items
  auto expected{ 0u };
  auto count{ DEFAULT_TEST_CAPACITY };
  while ( q.front() ) {
    ASSERT_EQ( q.count(), count );
    auto item = *q.front();
    q.pop();
    ASSERT_EQ( item, expected );
    count--;
    expected++;
  }

  ASSERT_EQ( q.is_empty(), true );
  ASSERT_EQ( q.count(), 0 );
  auto item{ 0 };
  ASSERT_EQ( q.try_pop( item ), false );
}

TEST( FunctionalityTest, WrapAroundCorrectly ) {
  edp::SPSCQueue<int> q( DEFAULT_TEST_CAPACITY );
  edp::SPSCQueueTester<int> q_tester( &q );

  // fill q
  auto i{ 0u };
  while ( q.try_push( i ) ) {
    i++;
  }

  // pop 3 times
  q.pop();
  q.pop();
  q.pop();

  // push 3 new items
  q.push( -1 );
  q.push( -2 );
  q.push( -3 );

  ASSERT_EQ( q.is_full(), true );
  ASSERT_EQ( q.try_push( 0 ), false );

  // because of the extra slot (marked x), the queue should be formed as follows:
  // [-2][-3][x][3]..[-1], the last slot at index DEFAULT_TEST_CAPACITY
  ASSERT_EQ( *q.front(), 3 );
  ASSERT_EQ( q_tester.slots_[ 0 ], -2 );
  ASSERT_EQ( q_tester.slots_[ DEFAULT_TEST_CAPACITY ], -1 );

  // empty the queue and check that last item is -3
  auto last{ 0u };
  while ( q.front() ) {
    last = *q.front();
    q.pop();
  }
  ASSERT_EQ( last, -3 );
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
