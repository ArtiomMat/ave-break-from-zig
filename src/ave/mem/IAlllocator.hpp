#include <utility>
#include <cstddef>

namespace ave::mem {
class IAllocator {
public:
  virtual ~IAllocator() = default;

  template<typename T> T *Allocate(size_t n = 1) {
    return static_cast<T*>(AllocateBytes(n * sizeof (T), alignof (T)));
  }

  template<typename T> void Free(T *ptr) {
    FreeBytes(ptr, alignof (T));
  }

  template<typename T> T *Create(T&& data) {
    T* ptr = Allocate<T>();
    *ptr = std::forward(data);
    return ptr;
  }

  template <typename T> void Destroy(T *ptr) {
    Free(ptr);
  }

protected:
  virtual void *AllocateBytes(size_t n, size_t align) = 0;
  virtual void *FreeBytes(void* ptr, size_t align) = 0;
};
} // namespace ave::mem
