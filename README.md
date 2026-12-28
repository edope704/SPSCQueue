# SPSCQueue

A lightweight, cache-line aligned, lock-free Single-Producer Single-Consumer (SPSC) queue implemented in C++20.

```cpp
#include "SPSCQueue.hpp"

namespace edp {
template <class T>
class SPSCQueue;
}
```
## Features
- Properly manages object lifetimes and supports non-default-constructible and non-trivially constructible types with ```std::allocator```
- Aligns indexes to ```2 * std::hardware_interference_size```to avoid false sharing (even on processors supporting adjacent line prefetching).
- Optimizes full-queue checks by accessing cached indexes.

## Interface

### Constructor & Destructor

```cpp
explicit SPSCQueue(size_t capacity = 1);
```
* **Description**: Constructs a queue capable of storing up to `capacity` items.
* **Parameters**: `capacity` - The maximum number of elements the queue can hold. If set to `0`, it defaults to `1`.
* **Note**: An extra internal slot is allocated to differentiate between empty and full states.

```cpp
~SPSCQueue();
```
* **Description**: Cleans up remaining elements by popping them, and deallocates the internal buffer.

```cpp
SPSCQueue(const SPSCQueue&) = delete;
SPSCQueue& operator=(const SPSCQueue&) = delete;
```
* **Description**: Copy construction and copy assignment are deleted.

---

### Producer Methods (Writer Thread)

```cpp
[[nodiscard]] bool try_push(const T& item) noexcept;
```
* **Description**: Non-blocking enqueue. Tries to push an item to the back of the queue.
* **Parameters**: `item` - The item to be inserted.
* **Returns**: `true` if the item was successfully pushed, or `false` if the queue is full.

```cpp
void push(const T& item) noexcept;
```
* **Description**: Blocking / busy-wait enqueue. Continuously retries until space is available in the queue, then writes the item.
* **Parameters**: `item` - The item to be inserted.

---

### Consumer Methods (Reader Thread)

```cpp
[[nodiscard]] T* front() const noexcept;
```
* **Description**: Peeks at the front of the queue without removing it.
* **Returns**: Pointer to the front item in the queue, or `nullptr` if the queue is empty.

```cpp
void pop() noexcept;
```
* **Description**: Removes the first element from the queue. Intended to be used following a `front()` call that returned a non-null pointer (safely returns if the queue is empty).

```cpp
[[nodiscard]] bool try_pop(T& target) noexcept;
```
* **Description**: Non-blocking dequeue. Copies the first item into `target`, removes it from the queue, and destroys it.
* **Parameters**: `target` - Reference to an existing object where the popped value will be stored.
* **Returns**: `true` if an item was popped and written to `target`, `false` if the queue is empty.

---

### State & Capacity Inspection

These methods can be called from either thread:

```cpp
[[nodiscard]] bool is_empty() const noexcept;
```
* **Returns**: `true` if the queue currently contains no elements, `false` otherwise.

```cpp
[[nodiscard]] bool is_full() const noexcept;
```
* **Returns**: `true` if the queue has reached its maximum usable capacity, `false` otherwise.

```cpp
[[nodiscard]] size_t count() const noexcept;
```
* **Returns**: Approximate number of items currently stored in the queue.

```cpp
[[nodiscard]] size_t capacity() const noexcept;
```
* **Returns**: The maximum number of usable items the queue can hold.

---

## Benchmarks

- **CPU:**: `Intel Core i7-1255U` (2 P-cores / 4 threads up to 4.7 GHz)
- **Cache**: 352 Kib L1d, 6.5 Mib L2, 12 Mib L3
- **OS / Power:** Fedora Linux 45 (kernel `7.3.8-300.fc45.x86_64`) with `performance` governor
- **Compiler:** GCC 16.2.1 (`-O3`, C++23)
- **Setup**: See `src/SPSCQueueBenchmark/Config.hpp`

### Same P-Core — Cores 0 & 1 (HyperThread siblings), shared L1d/L2/L3

| Benchmark | `edp::SPSCQueue` | `rigtorp::SPSCQueue` |
| :--- | :---: | :---: |
| Decoupled Throughput (Mops/s) | **729.2** | 587.0 |
| Bounded Throughput (Mops/s) | **717.4** | 662.6 |
| RTT (ns) | **41** | 43 |

### Cross P-Core — Cores 0 & 2, separate L1d/L2, shared L3

| Benchmark | `edp::SPSCQueue` | `rigtorp::SPSCQueue` |
| :--- | :---: | :---: |
| Decoupled Throughput (Mops/s) | **904.0** | 744.1 |
| Bounded Throughput (Mops/s) | **72.8** | 65.3 |
| RTT (ns) | 172 | **142** |
