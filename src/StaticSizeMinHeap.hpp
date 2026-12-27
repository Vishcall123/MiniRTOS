#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <concepts>
#include <cstdint>
#include <utility>

// enforce access of an ID parameter for the StaticSizeMinHeap
template<typename T>
concept HasID = requires(const T& obj) {
    { obj.id } -> std::convertible_to<std::size_t>;
};
template<
    HasID T,
    std::size_t capacity,
    typename Compare = std::less<T>
>
class MinHeap {
    static_assert(capacity <= 255, "Heap positions cannot exceed uint8_t range");
public:
    [[nodiscard]] bool push(const T& value) {
        if (heapSize == capacity || value.id >= capacity || heapPositions[value.id] != 0) {
            return false;
        }

        heapSize++;
        heap[heapSize] = value;
        heapPositions[value.id] = heapSize;

        upHeap(heapSize);

        return true;
    } 

    [[nodiscard]] std::optional<T> pop() {
        if (empty()) {
            return std::nullopt;
        }

        T item = heap[1];
        (void) remove(item.id);

        return item;
    }

    [[nodiscard]] std::optional<T> top() const {   
        if (empty()) {
            return std::nullopt;
        }
        
        return heap[1];
    }

   [[nodiscard]] bool remove(std::size_t id) {
        if (id >= capacity || heapPositions[id] == 0) {
            return false;
        }

        const std::size_t indexSwap = heapPositions[id];

        heap[indexSwap] = heap[heapSize];
        --heapSize;

        heapPositions[id] = 0;

        if (indexSwap <= heapSize) {
            heapPositions[heap[indexSwap].id] = indexSwap;

            if (indexSwap > 1 &&
                compare(heap[indexSwap], heap[indexSwap / 2])) {
                upHeap(indexSwap);
            } else {
                downHeap(indexSwap);
            }
        }

        return true;
    }   


    [[nodiscard]] bool empty() const noexcept{
        return heapSize == 0;
    }


    
private:
    void swapNodes(std::size_t pos1, std::size_t pos2) {
        //all swaps must swap the heap AND swap positions in the positions.

        std::swap(heap[pos1], heap[pos2]);
        heapPositions[heap[pos1].id] = pos1;
        heapPositions[heap[pos2].id] = pos2;
    }

    void upHeap(std::size_t index) {
        while (index > 1) {
            const std::size_t parent = index / 2;

            if (!compare(heap[index], heap[parent])) {
                break;
            }

            swapNodes(index, parent);
            index = parent;
        }
    }

    void downHeap(std::size_t index) {
        while (true) {
            const std::size_t left = index * 2;
            const std::size_t right = index * 2 + 1;
            std::size_t smallest = index;

            if (left <= heapSize &&
                compare(heap[left], heap[smallest])) {
                smallest = left;
            }

            if (right <= heapSize &&
                compare(heap[right], heap[smallest])) {
                smallest = right;
            }

            if (smallest == index) {
                break;
            }

            swapNodes(index, smallest);
            index = smallest;
        }
    }

    std::array<T, capacity + 1> heap{};
    std::size_t heapSize = 0;
    Compare compare{};
    std::array<std::uint8_t, capacity> heapPositions{};
};
