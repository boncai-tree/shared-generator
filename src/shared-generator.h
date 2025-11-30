#pragma once

#include <optional>

namespace ct {

template <typename T>
class SharedGenerator {
public:
  std::optional<T> next();

private:
};

} // namespace ct
