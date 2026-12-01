#include <cstddef>
#include <functional>

namespace ave::core {
struct TypeId {
  size_t inner;

  TypeId() = default;

  template <typename T> static constexpr TypeId Of() {
    static const char phantom = 0;
    return TypeId(reinterpret_cast<size_t>(&phantom));
  }
};
} // namespace ave::core

namespace std {
template <> struct hash<ave::core::TypeId> {
  std::size_t operator()(const ave::core::TypeId &type_id) const noexcept {
    return std::hash<std::size_t>{}(type_id.inner);
  }
};
} // namespace std
