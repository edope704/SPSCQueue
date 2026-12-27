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

#include <type_traits>

struct Dummy {
    Dummy( int i, char c, float f ) : i_{ i }, c_{ c }, f_{ f } {}
    Dummy& operator=( const Dummy& other ) {
      i_ = other.i_;
      c_ = other.c_;
      f_ = other.f_;
      return *this;
    }

    bool operator==( const Dummy& other ) const {
      return ( other.i_ == i_ && other.c_ == c_ && other.f_ == f_ );
    }

    int i_;
    char c_;
    float f_;
};

template <typename Cap>
class FunctionalityTest : public ::testing::Test {
  protected:
    static constexpr size_t kCapacity = Cap::value;
};

using QueueCapacities = ::testing::Types<
    std::integral_constant<size_t, 1>,   // min valid (internal capacity_ = 2, pow2)
    std::integral_constant<size_t, 10>,  // internal capacity_ = 11 (non-pow2)
    std::integral_constant<size_t, 15>,  // internal capacity_ = 16 (pow2)
    std::integral_constant<size_t, 16>   // internal capacity_ = 17 (non-pow2)
    >;

TYPED_TEST_SUITE( FunctionalityTest, QueueCapacities );

TYPED_TEST( FunctionalityTest, ANewQueueIsEmpty ) {
  constexpr auto capacity = TestFixture::kCapacity;
  edp::SPSCQueue<int, capacity> q;

  ASSERT_EQ( q.capacity(), capacity );
  ASSERT_EQ( q.count(), 0 );
  ASSERT_EQ( q.is_empty(), true );
  ASSERT_EQ( q.front(), nullptr );
}

TYPED_TEST( FunctionalityTest, TryEmplaceUntilFull ) {
  constexpr auto capacity = TestFixture::kCapacity;
  edp::SPSCQueue<Dummy, capacity> q;

  // fill q
  auto i{ 0u };
  auto c{ 'A' };
  auto f{ 0.f };

  while ( q.try_emplace( i++, c++, f++ ) ) {
  }

  ASSERT_EQ( q.count(), capacity );
  ASSERT_EQ( q.is_full(), true );
  ASSERT_EQ( q.try_emplace( i, c, f ), false );
  ASSERT_NE( q.front(), nullptr );

  // check if items were correctly pushed
  i = 0;
  c = 'A';
  f = 0;
  Dummy expected( i, c, f );
  for ( auto j{ 0u }; j < capacity; j++ ) {
    ASSERT_NE( q.front(), nullptr );
    ASSERT_EQ( *q.front(), expected );
    q.pop();
    expected.i_++;
    expected.c_++;
    expected.f_++;
  }
  ASSERT_EQ( q.is_empty(), true );
}

TYPED_TEST( FunctionalityTest, TryPushUntilFull ) {
  constexpr auto capacity = TestFixture::kCapacity;
  edp::SPSCQueue<int, capacity> q;

  // fill q
  auto i{ 0u };
  while ( q.try_push( i ) ) {
    i++;
  }

  ASSERT_EQ( q.count(), capacity );
  ASSERT_EQ( q.is_full(), true );
  ASSERT_EQ( q.try_push( i ), false );
  ASSERT_NE( q.front(), nullptr );

  // check if items were correctly pushed
  for ( auto j{ 0u }; j < capacity; j++ ) {
    ASSERT_NE( q.front(), nullptr );
    ASSERT_EQ( *q.front(), j );
    q.pop();
  }
  ASSERT_EQ( q.is_empty(), true );
}

TYPED_TEST( FunctionalityTest, PopUntilEmpty ) {
  constexpr auto capacity = TestFixture::kCapacity;
  edp::SPSCQueue<int, capacity> q;

  // fill q
  auto i{ 0u };
  while ( q.try_push( i ) ) {
    i++;
  }

  // empty queue while checking popped items
  auto expected{ 0u };
  auto count{ capacity };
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

TYPED_TEST( FunctionalityTest, WrapAroundCorrectly ) {
  constexpr auto capacity = TestFixture::kCapacity;
  edp::SPSCQueue<int, capacity> q;

  auto next_push{ 0 };
  auto next_pop{ 0 };
  auto item{ 0 };

  // 1) fill q
  while ( q.try_push( next_push ) ) {
    next_push++;
  }
  ASSERT_EQ( q.is_full(), true );

  // 2) pop half the elements (ceil so capacity 1 pops 1 element)
  const auto half = ( capacity + 1 ) / 2;
  for ( size_t j{ 0 }; j < half; j++ ) {
    ASSERT_EQ( q.try_pop( item ), true );
    ASSERT_EQ( item, next_pop );
    next_pop++;
  }

  // 3) fill and pop 3 more times
  for ( auto round{ 0u }; round < 3; round++ ) {
    while ( q.try_push( next_push ) ) {
      next_push++;
    }
    ASSERT_EQ( q.is_full(), true );

    while ( q.try_pop( item ) ) {
      ASSERT_EQ( item, next_pop );
      next_pop++;
    }
    ASSERT_EQ( q.is_empty(), true );
  }

  ASSERT_EQ( next_pop, next_push );
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif
