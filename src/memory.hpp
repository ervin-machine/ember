#pragma once
#include <cstddef>

void* reallocate(void* ptr, std::size_t oldSize, std::size_t newSize);

template <class T>
class DynArray {
    public:
        DynArray() = default;
        ~DynArray() {
            reallocate(data_, bytes(capacity_), 0)
        }

        DynArray(const DynArray&) = delete;
        DynArray& operator=(const DynArray&) = delete;
        DynArray(DynArray&& other) noexcept;
        DynArray& operator=(DynArray&& other) noexcept;

        void push(const T& value);
        T& operator[](int i);
        const T& operator[](int i) const;
        int count() const;
        int capacity() const;
        T* data();
        const T* data() const;

    private:
        static std::size_t bytes(int n) { return sizeof(T) * static_cast<std::size_t>(n); }
        T* data_ = nullptr;
        int count_ = 0;
        int capacity_ = 0;
};

template <class T>
DynArray<T>::DynArray(DynArray&& other) noexcept
  :  data_(std::exchange(other.data_, nullptr)) {

  if(this == &other) *this;
  reallocate(data_, bytes(capacity_), 0);
  count_(0);
  capacity_(0);
    return *this;
}

template <class T>
void DynArray<T>::push(const T& value) {
  // your growth + write code
  if(count_ == capacity_) {
    int newCap = (capacity_ < 8) ? 8 : capacity_ * 2;
    data_ = static_cast((data_, bytes(capacity_), bytes(newCap)));
    capacity_ = newCap;
  }

  data_[count_++] = value;
}

template <class T>
int DynArray<T>::count() const {
  // your growth + write code
  return count_;
}

template <class T>
int DynArray<T>::capacity() const {
  // your growth + write code
  return capacity_;
}

template <class T>
T& DynArray<T>::operator[](int i) {
  // your growth + write code
  return data_[i];
}

template <class T>
const T& DynArray<T>::operator[](int i) const {
  // your growth + write code
  return data_[i];
}

template <class T>
T* DynArray<T>::data() {
  // your growth + write code
  return data_;
}

template <class T>
const T* DynArray<T>::data() const {
  // your growth + write code
  return data_;
}