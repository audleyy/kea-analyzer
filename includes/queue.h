#ifndef QUEUE_H
#define QUEUE_H

#include <cstddef>
#include <stdexcept>

using namespace std;

template<typename T>
class Queue {
private:
  T* data;
  size_t size;
  size_t capacity;
  size_t first;

  void resize() {
    if (size != capacity) return;

    size_t newCapacity;

    if (capacity == 0) {
      newCapacity = 1;
    } else {
      newCapacity = capacity * 2;
    }

    T* newData = new T[newCapacity];

    try {
      for (size_t i = 0; i < size; i++) {
        newData[i] = data[(first + i) % capacity];
      }
    } catch (...) {
      delete[] newData;
      throw;
    }

    delete[] data;
    data = newData;
    capacity = newCapacity;
    first = 0;
  }

public:
  Queue() {
    data = nullptr;
    size = 0;
    capacity = 0;
    first = 0;
  }

  Queue(const Queue& other) {
    data = nullptr;
    size = 0;
    capacity = 0;
    first = 0;

    *this = other;
  }

  Queue& operator=(const Queue& other) {
    if (this == &other) return *this;

    T* newData = nullptr;

    if (other.capacity > 0) {
      newData = new T[other.capacity];

      try {
        for (size_t i = 0; i < other.size; i++) {
          newData[i] = other.data[(other.first + i) % other.capacity];
        }
      } catch (...) {
        delete[] newData;
        throw;
      }
    }

    delete[] data;
    data = newData;
    size = other.size;
    capacity = other.capacity;
    first = 0;

    return *this;
  }

  void push(const T& value) {
    T temp = value;
    resize();

    data[(first + size) % capacity] = temp;
    size++;
  }

  T& front() {
    if (size == 0) throw out_of_range("queue is empty");

    return data[first];
  }

  const T& front() const {
    if (size == 0) throw out_of_range("queue is empty");

    return data[first];
  }

  void pop() {
    if (size == 0) throw out_of_range("queue is empty");

    data[first] = T{};
    first = (first + 1) % capacity;
    size--;

    if (size == 0) first = 0;
  }

  size_t length() const {
    return size;
  }

  bool isEmpty() const {
    return size == 0;
  }

  void clear() {
    delete[] data;

    data = nullptr;
    size = 0;
    capacity = 0;
    first = 0;
  }

  ~Queue() {
    delete[] data;
  }
};

#endif
