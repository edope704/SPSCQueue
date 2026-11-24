#pragma once

#include <atomic>
#include <new>  // hardware_destructive_interference_size
#include <vector>

#ifdef __has_cpp_attribute
#ifdef __has_cpp_attribute( nodiscard )
#define EDP_SPSCQUEUE_NODISCARD [[nodiscard]]
#endif
#else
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
      if ( capacity_ > SIZE_MAX - 1 ) {
        capacity_ = SIZE_MAX - 1;
      }
      // needs one extra (empy) slot
      capacity_++;

      // dinamically allocate buffer
      slots_ = new T[ capacity_ ];
    }

    // Delete copy semantics
    SPSCQueue( const SPSCQueue& other ) = delete;
    SPSCQueue& operator=( const SPSCQueue& other ) = delete;

    ~SPSCQueue() {
      // pop all items
      while ( front() ) {
        pop();
      }
      delete slots_;
    }

    /*
     * Tries pushing an item at the back of the queue
     * @param item the item to push
     * @return true if the item was succesfully pushed, false otherwise
     */
    EDP_SPSCQUEUE_NODISCARD inline bool try_push( const T& item ) noexcept {
      const auto write_idx = write_idx_.load( std::memory_order_relaxed );
      const auto read_idx = read_idx_.load( std::memory_order_acquire );

      const auto next_write_idx = ( write_idx + 1 ) % capacity_;

      // check if slots_ is full
      if ( next_write_idx == read_idx ) {
        return false;
      }
      slots_[ write_idx_ ] = item;

      write_idx_.store( next_write_idx, std::memory_order_release );
      return true;
    }

    /*
     * Pushes item at the back of the queue.
     * This operation is blocking, as it keeps trying to push until a slot become available.
     *
     * @param item The item to push
     */
    void inline push( const T& item ) noexcept {
      const auto write_idx = write_idx_.load( std::memory_order_relaxed );
      auto read_idx = read_idx_.load( std::memory_order_acquire );

      const auto next_write_idx = ( write_idx + 1 ) % capacity_;

      // wait while slots_ is full
      while ( next_write_idx == read_idx ) {
        read_idx = read_idx_.load( std::memory_order_acquire );
      }
      slots_[ write_idx_ ] = item;

      write_idx_.store( next_write_idx, std::memory_order_release );
    }

    /*
     * @returns A pointer to the first item in queue
     */
    EDP_SPSCQUEUE_NODISCARD inline T* front() const noexcept {
      const auto write_idx = write_idx_.load( std::memory_order_acquire );
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );

      // return nullptr if the queue is empty
      if ( write_idx == read_idx ) {
        return nullptr;
      }
      return &slots_[ read_idx ];
    }

    /*
     * Assign the first item to target, than remove it from the queue and destroy it
     * @param target Existing output object
     * @return True if target was overwritten, false otherwise (queue is empty)
     */
    EDP_SPSCQUEUE_NODISCARD inline bool try_pop( T& target ) noexcept {
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );
      const auto write_idx = write_idx_.load( std::memory_order_acquire );

      // return if the queue is empty
      if ( read_idx == write_idx ) return false;
      // else save to target
      target = slots_[ read_idx ];

      // delete the item
      ~slots_[ read_idx ];

      const auto next_read_idx = ( read_idx_ + 1 ) % capacity_;
      read_idx_.store( next_read_idx, std::memory_order_release );
      return true;
    }

    /*
     * Destroy and remove the first item
     * This is supposedly used after a front() operation returned a non-null pointer.
     */
    void inline pop() noexcept {
      const auto read_idx = read_idx_.load( std::memory_order_relaxed );
      const auto write_idx = write_idx_.load( std::memory_order_acquire );

      // return if the queue is empty
      if ( read_idx == write_idx ) return;

      // delete the element
      ~slots_[ read_idx ];

      const auto next_read_idx = ( read_idx_ + 1 ) % capacity_;
      read_idx_.store( next_read_idx, std::memory_order_release );
    }

    EDP_SPSCQUEUE_NODISCARD inline bool is_empty() const noexcept {
      return read_idx_.load( std::memory_order_acquire ) ==
             write_idx_.load( std::memory_order_acquire );
    }

    EDP_SPSCQUEUE_NODISCARD inline bool is_full() const noexcept {
      return ( write_idx_.load( std::memory_order_acquire ) + 1 ) % capacity_ ==
             read_idx_.load( std::memory_order_acquire );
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
    static constexpr size_t k_cache_line_size = std::hardware_destructive_interference_size;
#else
    static constexpr size_t k_cache_line_size = 64;
#endif

    size_t capacity_;
    T* slots_;

    // Align to to avoid false sharing
    // The alignment is twice the size of the cache line to avoid performance
    // issues in cpus supporting adjacent line prefetcher
    alignas( 2 * k_cache_line_size ) std::atomic<size_t> read_idx_{ 0 };
    alignas( 2 * k_cache_line_size ) std::atomic<size_t> write_idx_{ 0 };

    template <class U>
    friend struct SPSCQueueTester;
};

}  // namespace edp