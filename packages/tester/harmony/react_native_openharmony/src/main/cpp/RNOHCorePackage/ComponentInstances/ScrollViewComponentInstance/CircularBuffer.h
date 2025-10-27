#ifndef RNOHCOREPACKAGE_COMPONENTINSTANCES_SCROLLVIEWCOMPONENTINSTANCE_CIRCULARBUFFER_H
#define RNOHCOREPACKAGE_COMPONENTINSTANCES_SCROLLVIEWCOMPONENTINSTANCE_CIRCULARBUFFER_H

// Implementation taken from react-native-gesture-handler CircularBuffer
// https://github.com/software-mansion/react-native-gesture-handler/blob/main/packages/react-native-gesture-handler/src/web/tools/CircularBuffer.ts

#include <cstdint>
#include <vector>

namespace rnoh {
template <typename T>
class CircularBuffer {
 private:
  size_t capacity_;
  std::vector<T> buffer_;
  size_t index_;
  size_t size_;

 public:
  explicit CircularBuffer(size_t size) : capacity_(size), index_(0), size_(0) {
    buffer_.resize(size);
  }

  void push(const T& element) {
    buffer_[index_] = element;
    index_ = (index_ + 1) % capacity_;
    size_ = std::min(size_ + 1, capacity_);
  }

  const T& get(size_t at) const {
    if (size_ == capacity_) {
      return buffer_[(index_ + at) % capacity_];
    } else {
      return buffer_[at];
    }
  }

  void clear() noexcept {
    std::fill(buffer_.begin(), buffer_.end(), T{});
    index_ = 0;
    size_ = 0;
  }

  size_t size() const noexcept {
    return size_;
  }
};

} // namespace rnoh

#endif // RNOHCOREPACKAGE_COMPONENTINSTANCES_SCROLLVIEWCOMPONENTINSTANCE_CIRCULARBUFFER_H
