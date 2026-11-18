#include <gtest/gtest.h>

#include "SPSCQueue.hpp"

#define DEFAULT_CAPACITY 5

TEST( UnitTest, Constructor ) {
  edp::SPSCQueue<int> q( DEFAULT_CAPACITY );
  ASSERT_EQ( q.capacity(), DEFAULT_CAPACITY );
  ASSERT_EQ( q.count(), 0 );
}

TEST( UnitTest, Push ) { edp::SPSCQueue<int> q( DEFAULT_CAPACITY ); }

TEST( UnitTest, Front ) { edp::SPSCQueue<int> q( DEFAULT_CAPACITY ); }

TEST( UnitTest, Pop ) { edp::SPSCQueue<int> q( DEFAULT_CAPACITY ); }

TEST( UnitTest, EmptyStatus ) { edp::SPSCQueue<int> q( DEFAULT_CAPACITY ); }

TEST( UnitTest, FullStatus ) { edp::SPSCQueue<int> q( 1 ); }

TEST( UnitTest, Count ) { edp::SPSCQueue<int> q( DEFAULT_CAPACITY ); }