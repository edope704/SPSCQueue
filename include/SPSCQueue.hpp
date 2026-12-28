#pragma once

#include <atomic>
#include <memory>  // allocator, construct_at, destroy_at
#include <new>     // hardware_destructive_interference_size
#include <vector>

#if defined( __has_cpp_attribute )
#if __has_cpp_attribute( nodiscard )
#define EDP_SPSCQUEUE_NODISCARD [[nodiscard]]
#endif
#endif
#ifndef EDP_SPSCQUEUE_NODISCARD
#define EDP_SPSCQUEUE_NODISCARD
#endif

namespace edp {

template <class T>
class SPSCQueue {
  public:
    SPSCQueue( size_t capacity ) : capacity_{ capacity } {
      // queue has at least one slot
      if ( capacity_ < 1 ) {
        capacity_ = 1;
      }
      // prevent overflowing size_t
      if ( capacity_ > SIZE_MAX - 2 * k_queue_padding - 1 ) {
        capacity_ = SIZE_MAX - 2 * k_queue_padding - 1;
      }
      // needs one extra (empy) slot
      capacity_++;

      // dynamically allocate raw uninitialized buffer
      slots_ = std::allocator_traits<std::allocator<T>>::allocate(
          alloc_, capacity_ + 2 * k_queue_padding );
    }

    // Delete copy semantics
    SPSCQueue( const SPSCQueue& other ) = delete;
    SPSCQueue& operator=( const SPSCQueue& other ) = delete;

    ~SPSCQueue() {
      // pop all items
      while ( front() ) {
        pop();
      }
      std::allocator_traits<std::allocator<T>>::deallocate( alloc_, slots_,
                                                            capacity_ + 2 * k_queue_padding );
    }

    /*
     * @brief Constructs an item in-place and inserts it into the queue
     * @param args Constructor arguments
     * @return True if the item was succesfully inserted, false otherwise
     */
    template <typename... Args>
    EDP_SPSCQUEUE_NODISCARD inline bool try_emplace( Args&&... args ) noexcept(
        std::is_nothrow_constructible_v<T, Args&&...> )
      requires( std::is_constructible_v<T, Args&&...> )
    {
      const auto write_idx = write_idx_.load( std::memory_order_relaxed );

      const auto next_write_idx = ( write_idx + 1 == capacity_ ? 0 : write_idx + 1 );

      // check if slots_ is full
      if ( next_write_idx == read_idx_cache_ ) [[unlikely]] {
        read_idx_cache_ = read_idx_.load( std::memory_order_acquire );
        if ( next_write_idx == read_idx_cache_ ) {
          return false;
        }
      }
      std::construct_at( &slots_[ write_idx + k_queue_padding ], std::forward<Args>( args )... );

      write_idx_.store( next_write_idx, std::memory_order_release );
      return true;
    }

    /*
     * @brief Constructs an item in-place and inserts it into the queue. Spinlocks until a queue
     * slot is available
     * @param args Constructor arguments
     */
    template <typename... Args>
    inline void emplace( Args&&... args ) noexcept( std::is_nothrow_constructible_v<T, Args&&...> )
      requires( std::is_constructible_v<T, Args&&...> )
    {
      const auto write_idx = write_idx_.load( std::memory_order_relaxed );

      const auto next_write_idx = ( write_idx + 1 == capacity_ ? 0 : write_idx + 1 );

      // wait while slots_ is full
      if ( next_write_idx == read_idx_cache_ ) [[unlikely]] {
        do {
          read_idx_cache_ = read_idx_.load( std::memory_order_acquire );
        } while ( next_write_idx == read_idx_cache_ );
      }
      std::construct_at( &slots_[ write_idx + k_queue_padding ], std::forward<Args>( args )... );

      write_idx_.store( next_write_idx, std::memory_order_release );
    }

    /*
     * Tries pushing an item at the back of the queue
     * @param item the item to push
     * @return true if the item was succesfully pushed, false otherwise
     */
    EDP_SPSCQUEUE_NODISCARD inline bool try_push( const T& item ) noexcept(
        std::is_nothrow_copy_constructible_v<T> )
      requires std::is_copy_constructible_v<T>
    {
      return try_emplace( item );
    }

    /*
     * Pushes item at the back of the queue. Spinlocks until a queue slot is available.
     *
     * @param item The item to push
     */
    void inline push( const T& item ) noexcept( std::is_nothrow_copy_constructible_v<T> )
      requires std::is_copy_constructible_v<T>
    {
      emplace( item );
    }

    /*
     * @returns A pointer to the first item in queue
     */
    EDP_SPSCQUEUE_NODISCARD inline T* front() noexcept {
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );

      // check if slots_ is empty
      if ( read_idx == write_idx_cache_ ) [[unlikely]] {
        write_idx_cache_ = write_idx_.load( std::memory_order_acquire );
        if ( read_idx == write_idx_cache_ ) {
          return nullptr;
        }
      }
      return &slots_[ read_idx + k_queue_padding ];
    }

    /*
     * Assign the front item to target, than remove it from the queue and destroy it. item is moved
     * if it's move assignable, copied otherwise
     * @param target Existing output object
     * @return True if target was overwritten, false otherwise (queue is empty)
     */
    EDP_SPSCQUEUE_NODISCARD inline bool try_pop( T& target ) noexcept(
        std::is_move_assignable_v<T> ? std::is_nothrow_move_assignable_v<T>
                                     : std::is_nothrow_copy_assignable_v<T> )
      requires( std::is_move_assignable_v<T> || std::is_copy_assignable_v<T> )
    {
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );

      // check if slots_ is empty
      if ( read_idx == write_idx_cache_ ) [[unlikely]] {
        write_idx_cache_ = write_idx_.load( std::memory_order_acquire );
        if ( read_idx == write_idx_cache_ ) return false;
      }

      if constexpr ( std::is_move_assignable_v<T> ) {
        target = std::move( slots_[ read_idx + k_queue_padding ] );
      } else {
        target = slots_[ read_idx + k_queue_padding ];
      }

      // delete the item
      std::destroy_at( &slots_[ read_idx + k_queue_padding ] );

      const auto next_read_idx = ( read_idx + 1 == capacity_ ? 0 : read_idx + 1 );
      read_idx_.store( next_read_idx, std::memory_order_release );
      return true;
    }

    /*
     * Destroy and remove the first item
     * This is supposedly used after a front() operation returned a non-null pointer.
     */
    void inline pop() noexcept {
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );

      if ( read_idx == write_idx_cache_ ) [[unlikely]] {
        write_idx_cache_ = write_idx_.load( std::memory_order_acquire );
        if ( read_idx == write_idx_cache_ ) return;
      }

      // delete the element
      std::destroy_at( &slots_[ read_idx + k_queue_padding ] );

      const auto next_read_idx = ( read_idx + 1 == capacity_ ? 0 : read_idx + 1 );
      read_idx_.store( next_read_idx, std::memory_order_release );
    }

    EDP_SPSCQUEUE_NODISCARD inline bool is_empty() const noexcept {
      return read_idx_.load( std::memory_order_acquire ) ==
             write_idx_.load( std::memory_order_acquire );
    }

    EDP_SPSCQUEUE_NODISCARD inline bool is_full() const noexcept {
      const auto wi = write_idx_.load( std::memory_order_acquire );
      const auto next_wi = ( wi + 1 == capacity_ ? 0 : wi + 1 );
      return next_wi == read_idx_.load( std::memory_order_acquire );
    }

    /*
     * @return the number of items in the queue
     */
    EDP_SPSCQUEUE_NODISCARD inline size_t count() const noexcept {
      const auto wi = write_idx_.load( std::memory_order_acquire );
      const auto ri = read_idx_.load( std::memory_order_acquire );
      return wi >= ri ? wi - ri : capacity_ - ri + wi;
    }

    EDP_SPSCQUEUE_NODISCARD inline size_t capacity() const noexcept { return capacity_ - 1; }

  private:
#ifdef __cpp_lib_hardware_interference_size
    static constexpr size_t k_false_sharing_size = std::hardware_destructive_interference_size;
#else
    static constexpr size_t k_false_sharing_size = 64;
#endif

    static constexpr size_t k_queue_padding =
        k_false_sharing_size <= sizeof( T ) ? 0 : ( k_false_sharing_size - 1 ) / sizeof( T ) + 1;

    size_t capacity_;
    T* slots_;
    [[no_unique_address]] std::allocator<T> alloc_;

    // Align to cache line size to avoid false sharing
    // The alignment is twice the size of the cache line to avoid performance
    // issues in cpus supporting adjacent line prefetcher
    alignas( 2 * k_false_sharing_size ) std::atomic<size_t> read_idx_{ 0 };
    alignas( 2 * k_false_sharing_size ) std::atomic<size_t> write_idx_{ 0 };

    alignas( 2 * k_false_sharing_size ) size_t read_idx_cache_{ 0 };
    alignas( 2 * k_false_sharing_size ) size_t write_idx_cache_{ 0 };
};

}  // namespace edp

#undef EDP_SPSCQUEUE_NODISCARD
