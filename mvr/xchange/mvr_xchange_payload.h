#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace mvr::xchange {

// The shared state outlives the transport when a caller retains a received file.
class ByteBudget {
  struct State {
    explicit State(std::size_t limit) : limit(limit) {}
    const std::size_t limit;
    std::atomic<std::size_t> used{0};
  };

public:
  class Reservation {
  public:
    Reservation() = default;
    Reservation(const Reservation &) = delete;
    Reservation &operator=(const Reservation &) = delete;
    Reservation(Reservation &&other) noexcept
        : state_(std::move(other.state_)), bytes_(other.bytes_) {}
    Reservation &operator=(Reservation &&other) noexcept {
      if (this != &other) {
        Release();
        state_ = std::move(other.state_);
        bytes_ = other.bytes_;
      }
      return *this;
    }
    ~Reservation() { Release(); }
    explicit operator bool() const { return bool(state_); }

  private:
    friend class ByteBudget;
    Reservation(std::shared_ptr<State> state, std::size_t bytes)
        : state_(std::move(state)), bytes_(bytes) {}
    void Release() {
      if (state_) state_->used.fetch_sub(bytes_, std::memory_order_relaxed);
    }
    std::shared_ptr<State> state_;
    std::size_t bytes_ = 0;
  };

  explicit ByteBudget(std::size_t limit) : state_(std::make_shared<State>(limit)) {}

  Reservation TryReserve(std::size_t bytes) const {
    auto used = state_->used.load(std::memory_order_relaxed);
    do {
      if (bytes > state_->limit - used) return {};
    } while (!state_->used.compare_exchange_weak(used, used + bytes,
                                                 std::memory_order_relaxed));
    return {state_, bytes};
  }

  std::size_t Used() const { return state_->used.load(std::memory_order_relaxed); }

private:
  std::shared_ptr<State> state_;
};

class Payload {
public:
  Payload() = default;
  explicit Payload(std::vector<std::uint8_t> bytes) {
    auto owner = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
    size_ = owner->size();
    capacity_ = owner->capacity();
    data_ = std::shared_ptr<const std::uint8_t>(owner, owner->data());
  }
  std::span<const std::uint8_t> Bytes() const { return data_ ? std::span<const std::uint8_t>(data_.get(), size_) : std::span<const std::uint8_t>{}; }
  std::size_t StorageBytes() const { return data_ ? capacity_ : 0; }

private:
  friend class PayloadBuffer;
  std::shared_ptr<const std::uint8_t> data_;
  std::size_t size_ = 0;
  std::size_t capacity_ = 0;
};

} // namespace mvr::xchange
