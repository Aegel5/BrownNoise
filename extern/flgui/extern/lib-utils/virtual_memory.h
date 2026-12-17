#pragma once

namespace virt_mem {
    void* alloc(size_t size);
    void free(void *, size_t size);
}