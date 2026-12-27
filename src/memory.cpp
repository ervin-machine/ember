#include "memory.h"
#include <cstdlib>

void* reallocate(void* ptr, std::size_t /*oldSize*/, std::size_t newSize) {
    if (newSize == 0) {
        std::free(ptr);
        return nullptr;
    }

    void* result = std::realloc(ptr, newSize);
    if (result == nullptr) std::abort();
    return result;
}