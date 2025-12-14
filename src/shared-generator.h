#pragma once

#include <coroutine>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace ct {

template <typename T>
class SharedGenerator {
public:
  struct promise_type;
  using handle_type = std::coroutine_handle<promise_type>;

  struct SharedState {
    handle_type handle;
    std::mutex mutex;

    ~SharedState() {
      if (handle) {
        handle.destroy();
      }
    }
  };

  struct promise_type {
    T* value_ptr = nullptr;
    bool should_move = false;

    SharedGenerator get_return_object() {
      auto state_ptr = std::make_shared<SharedState>();
      state_ptr->handle = handle_type::from_promise(*this);
      return SharedGenerator(state_ptr);
    }

    std::suspend_always initial_suspend() noexcept {
      return {};
    }

    std::suspend_always final_suspend() noexcept {
      return {};
    }

    std::suspend_always yield_value(const T& value) {
      value_ptr = const_cast<T*>(std::addressof(value));
      should_move = false;
      return {};
    }

    std::suspend_always yield_value(T&& value) {
      value_ptr = std::addressof(value);
      should_move = true;
      return {};
    }

    void return_void() noexcept {}

    void unhandled_exception() {
      throw;
    }
  };

  SharedGenerator() = default;

  SharedGenerator(const SharedGenerator&) = default;
  SharedGenerator& operator=(const SharedGenerator&) = default;

  SharedGenerator(SharedGenerator&& other) noexcept
      : SharedGenerator() {
    *this = std::move(other);
  }

  SharedGenerator& operator=(SharedGenerator&& other) noexcept {
    if (this != &other) {
      state_ptr = std::exchange(other.state_ptr, nullptr);
    }
    return *this;
  }

  std::optional<T> next() {
    if (state_ptr == nullptr) {
      return std::nullopt;
    }
    std::lock_guard lock(state_ptr->mutex);

    auto& handle = state_ptr->handle;
    if (!handle || handle.done()) {
      return std::nullopt;
    }

    auto& promise = handle.promise();
    promise.value_ptr = nullptr;

    handle.resume();
    if (promise.value_ptr == nullptr) {
      return std::nullopt;
    } else if (promise.should_move) {
      return std::move(*promise.value_ptr);
    } else {
      return *promise.value_ptr;
    }
  }

private:
  explicit SharedGenerator(std::shared_ptr<SharedState> ptr)
      : state_ptr(ptr) {}

  std::shared_ptr<SharedState> state_ptr;
};

} // namespace ct
