#pragma once

#include <coroutine>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <variant>

namespace ct {

template <typename T>
class SharedGenerator {
public:
  struct PromiseType;
  using promise_type = PromiseType;
  using HandleType = std::coroutine_handle<promise_type>;

  struct PromiseType {
    std::variant<std::monostate, const T*, T*> variant;
    std::mutex mutex;
    std::size_t ref_count = 0;

    SharedGenerator get_return_object() {
      return SharedGenerator(HandleType::from_promise(*this));
    }

    std::suspend_always initial_suspend() noexcept {
      return {};
    }

    std::suspend_always final_suspend() noexcept {
      return {};
    }

    std::suspend_always yield_value(T&& value) {
      variant = std::addressof(value);
      return {};
    }

    std::suspend_always yield_value(const T& value) {
      variant = std::addressof(value);
      return {};
    }

    void return_void() noexcept {}

    void unhandled_exception() {
      throw;
    }
  };

  SharedGenerator() = default;

  SharedGenerator(const SharedGenerator& other)
      : SharedGenerator() {
    *this = other;
  }

  SharedGenerator& operator=(const SharedGenerator& other) {
    if (this != &other) {
      *this = SharedGenerator(other.handle_);
    }
    return *this;
  }

  SharedGenerator(SharedGenerator&& other) noexcept
      : SharedGenerator() {
    *this = std::move(other);
  }

  SharedGenerator& operator=(SharedGenerator&& other) noexcept {
    if (this != &other) {
      handle_ = std::exchange(other.handle_, nullptr);
    }
    return *this;
  }

  std::optional<T> next() {
    if (!handle_) {
      return std::nullopt;
    }

    PromiseType& promise = handle_.promise();
    std::lock_guard lock(promise.mutex);

    if (handle_.done()) {
      return std::nullopt;
    }

    auto& variant = promise.variant;
    variant = std::monostate();

    handle_.resume();

    if (std::holds_alternative<const T*>(variant)) {
      return *std::get<const T*>(variant);
    } else if (std::holds_alternative<T*>(variant)) {
      return std::move(*std::get<T*>(variant));
    } else {
      return std::nullopt;
    }
  }

  ~SharedGenerator() {
    if (handle_) {
      auto& promise = handle_.promise();
      std::lock_guard lock(promise.mutex);
      if (--promise.ref_count == 0) {
        handle_.destroy();
      }
    }
  }

private:
  explicit SharedGenerator(HandleType handle)
      : handle_(handle) {
    if (handle) {
      std::lock_guard lock(handle_.promise().mutex);
      ++handle_.promise().ref_count;
    }
  }

  HandleType handle_ = nullptr;
};

} // namespace ct
