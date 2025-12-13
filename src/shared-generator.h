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
    std::optional<T> stored_value;
    T* rvalue_ptr = nullptr;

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
      rvalue_ptr = nullptr;
      stored_value.emplace(value);
      return {};
    }

    std::suspend_always yield_value(T&& value) {
      stored_value.reset();
      rvalue_ptr = std::addressof(value);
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
    if (handle.done()) {
      return std::nullopt;
    }

    auto& promise = handle.promise();

    promise.stored_value.reset();
    promise.rvalue_ptr = nullptr;

    handle.resume();
    if (promise.rvalue_ptr != nullptr) {
      return std::move(*promise.rvalue_ptr);
    } else if (promise.stored_value.has_value()) {
      return std::move(promise.stored_value);
    } else {
      return std::nullopt;
    }
  }

private:
  explicit SharedGenerator(std::shared_ptr<SharedState> ptr)
      : state_ptr(ptr) {}

  std::shared_ptr<SharedState> state_ptr;
};

} // namespace ct
