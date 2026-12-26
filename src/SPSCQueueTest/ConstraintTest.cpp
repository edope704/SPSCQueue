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
#include <utility>

namespace {

struct Pinned {
    Pinned( int a, double b ) : a_{ a }, b_{ b } {}
    Pinned() = delete;
    Pinned( const Pinned& ) = delete;
    Pinned& operator=( const Pinned& ) = delete;
    Pinned( Pinned&& ) = delete;
    Pinned& operator=( Pinned&& ) = delete;

    int a_;
    double b_;
};

struct MoveOnly {
    MoveOnly() = default;
    explicit MoveOnly( int v ) : v_{ v } {}
    MoveOnly( const MoveOnly& ) = delete;
    MoveOnly& operator=( const MoveOnly& ) = delete;
    MoveOnly( MoveOnly&& ) noexcept = default;
    MoveOnly& operator=( MoveOnly&& ) noexcept = default;

    int v_{ 0 };
};

struct CopyOnly {
    CopyOnly() = default;
    explicit CopyOnly( int v ) : v_{ v } {}
    CopyOnly( const CopyOnly& ) noexcept = default;
    CopyOnly& operator=( const CopyOnly& ) noexcept = default;
    CopyOnly( CopyOnly&& ) = delete;
    CopyOnly& operator=( CopyOnly&& ) = delete;

    int v_{ 0 };
};

struct NothrowOps {
    NothrowOps() noexcept = default;
    explicit NothrowOps( int v ) noexcept : v_{ v } {}
    NothrowOps( const NothrowOps& ) noexcept = default;
    NothrowOps& operator=( const NothrowOps& ) noexcept = default;
    NothrowOps( NothrowOps&& ) noexcept = default;
    NothrowOps& operator=( NothrowOps&& ) noexcept = default;

    int v_{ 0 };
};

struct ThrowingOps {
    ThrowingOps() noexcept( false ) {}
    explicit ThrowingOps( int v ) noexcept( false ) : v_{ v } {}
    ThrowingOps( const ThrowingOps& other ) noexcept( false ) : v_{ other.v_ } {}
    ThrowingOps& operator=( const ThrowingOps& other ) noexcept( false ) {
      v_ = other.v_;
      return *this;
    }
    ThrowingOps( ThrowingOps&& other ) noexcept( false ) : v_{ other.v_ } {}
    ThrowingOps& operator=( ThrowingOps&& other ) noexcept( false ) {
      v_ = other.v_;
      return *this;
    }

    int v_{ 0 };
};

struct ThrowingMoveNothrowCopy {
    ThrowingMoveNothrowCopy& operator=( const ThrowingMoveNothrowCopy& ) noexcept { return *this; }
    ThrowingMoveNothrowCopy& operator=( ThrowingMoveNothrowCopy&& ) noexcept( false ) {
      return *this;
    }
};

struct NothrowMoveThrowingCopy {
    NothrowMoveThrowingCopy& operator=( const NothrowMoveThrowingCopy& ) noexcept( false ) {
      return *this;
    }
    NothrowMoveThrowingCopy& operator=( NothrowMoveThrowingCopy&& ) noexcept { return *this; }
};

template <class Q, class... Args>
concept CanTryEmplace =
    requires( Q& q, Args&&... args ) { q.try_emplace( std::forward<Args>( args )... ); };

template <class Q, class... Args>
concept CanEmplace =
    requires( Q& q, Args&&... args ) { q.emplace( std::forward<Args>( args )... ); };

template <class Q, class T>
concept CanTryPush = requires( Q& q, const T& v ) { q.try_push( v ); };

template <class Q, class T>
concept CanPush = requires( Q& q, const T& v ) { q.push( v ); };

template <class Q, class T>
concept CanTryPop = requires( Q& q, T& v ) { q.try_pop( v ); };

}  // namespace

TEST( ConstraintTest, QueueIsNotCopyable ) {
  EXPECT_FALSE( std::is_copy_constructible_v<edp::SPSCQueue<int>> );
  EXPECT_FALSE( std::is_copy_assignable_v<edp::SPSCQueue<int>> );
}

TEST( ConstraintTest, EmplaceConstraints ) {
  using PinnedQ = edp::SPSCQueue<Pinned>;
  using IntQ = edp::SPSCQueue<int>;

  // Pinned is constructible from (int, double), not default-constructible or from invalid args
  EXPECT_TRUE( ( CanTryEmplace<PinnedQ, int, double> ) );
  EXPECT_TRUE( ( CanEmplace<PinnedQ, int, double> ) );
  EXPECT_FALSE( ( CanTryEmplace<PinnedQ> ) );
  EXPECT_FALSE( ( CanEmplace<PinnedQ> ) );
  EXPECT_FALSE( ( CanTryEmplace<PinnedQ, const char*, void*> ) );
  EXPECT_FALSE( ( CanEmplace<PinnedQ, const char*, void*> ) );

  EXPECT_TRUE( ( CanTryEmplace<IntQ, int> ) );
  EXPECT_TRUE( ( CanEmplace<IntQ, int> ) );
  EXPECT_FALSE( ( CanTryEmplace<IntQ, int, int> ) );
  EXPECT_FALSE( ( CanEmplace<IntQ, int, int> ) );
}

TEST( ConstraintTest, EmplaceNoexcept ) {
  using NothrowQ = edp::SPSCQueue<NothrowOps>;
  using ThrowingQ = edp::SPSCQueue<ThrowingOps>;

  EXPECT_TRUE( noexcept( std::declval<NothrowQ&>().try_emplace( 1 ) ) );
  EXPECT_TRUE( noexcept( std::declval<NothrowQ&>().emplace( 1 ) ) );

  EXPECT_FALSE( noexcept( std::declval<ThrowingQ&>().try_emplace( 1 ) ) );
  EXPECT_FALSE( noexcept( std::declval<ThrowingQ&>().emplace( 1 ) ) );
}

TEST( ConstraintTest, PushConstraints ) {
  using IntQ = edp::SPSCQueue<int>;
  using CopyOnlyQ = edp::SPSCQueue<CopyOnly>;
  using MoveOnlyQ = edp::SPSCQueue<MoveOnly>;
  using PinnedQ = edp::SPSCQueue<Pinned>;

  EXPECT_TRUE( ( CanTryPush<IntQ, int> ) );
  EXPECT_TRUE( ( CanPush<IntQ, int> ) );
  EXPECT_TRUE( ( CanTryPush<CopyOnlyQ, CopyOnly> ) );
  EXPECT_TRUE( ( CanPush<CopyOnlyQ, CopyOnly> ) );

  EXPECT_FALSE( ( CanTryPush<MoveOnlyQ, MoveOnly> ) );
  EXPECT_FALSE( ( CanPush<MoveOnlyQ, MoveOnly> ) );
  EXPECT_FALSE( ( CanTryPush<PinnedQ, Pinned> ) );
  EXPECT_FALSE( ( CanPush<PinnedQ, Pinned> ) );
}

TEST( ConstraintTest, PushNoexcept ) {
  using NothrowQ = edp::SPSCQueue<NothrowOps>;
  using ThrowingQ = edp::SPSCQueue<ThrowingOps>;

  EXPECT_TRUE( noexcept( std::declval<NothrowQ&>().try_push( std::declval<const NothrowOps&>() ) ) );
  EXPECT_TRUE( noexcept( std::declval<NothrowQ&>().push( std::declval<const NothrowOps&>() ) ) );

  EXPECT_FALSE(
      noexcept( std::declval<ThrowingQ&>().try_push( std::declval<const ThrowingOps&>() ) ) );
  EXPECT_FALSE( noexcept( std::declval<ThrowingQ&>().push( std::declval<const ThrowingOps&>() ) ) );
}

TEST( ConstraintTest, TryPopConstraints ) {
  using IntQ = edp::SPSCQueue<int>;
  using MoveOnlyQ = edp::SPSCQueue<MoveOnly>;
  using CopyOnlyQ = edp::SPSCQueue<CopyOnly>;
  using PinnedQ = edp::SPSCQueue<Pinned>;

  EXPECT_TRUE( ( CanTryPop<IntQ, int> ) );
  EXPECT_TRUE( ( CanTryPop<MoveOnlyQ, MoveOnly> ) );
  EXPECT_TRUE( ( CanTryPop<CopyOnlyQ, CopyOnly> ) );
  EXPECT_FALSE( ( CanTryPop<PinnedQ, Pinned> ) );
}

TEST( ConstraintTest, TryPopNoexcept ) {
  using NothrowQ = edp::SPSCQueue<NothrowOps>;
  using ThrowingQ = edp::SPSCQueue<ThrowingOps>;
  using CopyOnlyQ = edp::SPSCQueue<CopyOnly>;
  using MoveOnlyQ = edp::SPSCQueue<MoveOnly>;
  using ThrowingMoveQ = edp::SPSCQueue<ThrowingMoveNothrowCopy>;
  using NothrowMoveQ = edp::SPSCQueue<NothrowMoveThrowingCopy>;

  EXPECT_TRUE( noexcept( std::declval<NothrowQ&>().try_pop( std::declval<NothrowOps&>() ) ) );
  EXPECT_FALSE( noexcept( std::declval<ThrowingQ&>().try_pop( std::declval<ThrowingOps&>() ) ) );
  EXPECT_TRUE( noexcept( std::declval<MoveOnlyQ&>().try_pop( std::declval<MoveOnly&>() ) ) );
  EXPECT_TRUE( noexcept( std::declval<CopyOnlyQ&>().try_pop( std::declval<CopyOnly&>() ) ) );

  // When move-assignable, noexcept reflects move-assignability rather than copy-assignability
  EXPECT_FALSE( noexcept(
      std::declval<ThrowingMoveQ&>().try_pop( std::declval<ThrowingMoveNothrowCopy&>() ) ) );
  EXPECT_TRUE( noexcept(
      std::declval<NothrowMoveQ&>().try_pop( std::declval<NothrowMoveThrowingCopy&>() ) ) );
}

TEST( ConstraintTest, RuntimePinnedEmplaceFrontPop ) {
  edp::SPSCQueue<Pinned> q( 2 );
  EXPECT_TRUE( q.try_emplace( 42, 3.5 ) );
  ASSERT_NE( q.front(), nullptr );
  EXPECT_EQ( q.front()->a_, 42 );
  EXPECT_DOUBLE_EQ( q.front()->b_, 3.5 );
  q.pop();
  EXPECT_TRUE( q.is_empty() );
}

TEST( ConstraintTest, RuntimeMoveOnlyEmplaceAndTryPop ) {
  edp::SPSCQueue<MoveOnly> q( 2 );
  EXPECT_TRUE( q.try_emplace( 7 ) );
  MoveOnly out;
  EXPECT_TRUE( q.try_pop( out ) );
  EXPECT_EQ( out.v_, 7 );
  EXPECT_TRUE( q.is_empty() );
}

TEST( ConstraintTest, RuntimeCopyOnlyEmplaceAndTryPop ) {
  edp::SPSCQueue<CopyOnly> q( 2 );
  EXPECT_TRUE( q.try_emplace( 9 ) );
  CopyOnly out;
  EXPECT_TRUE( q.try_pop( out ) );
  EXPECT_EQ( out.v_, 9 );
  EXPECT_TRUE( q.is_empty() );
}

#if defined( __GNUC__ ) || defined( __clang__ )
#pragma GCC diagnostic pop
#endif