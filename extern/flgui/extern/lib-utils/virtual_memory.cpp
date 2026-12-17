
#include <cstddef>

#if defined(_WIN32) || defined(_WIN64)
    #include <windows.h>
#else
    #include <sys/mman.h>
#endif

namespace virt_mem {
    void* alloc(size_t size){
#if defined(_WIN32) || defined(_WIN64)
        // Резервируем и сразу разрешаем ленивый коммит всей памяти
        return VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
        // В Linux mmap по умолчанию выделяет память лениво (demand paging) [1]
        auto res = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
			if (res == reinterpret_cast<void*>(-1)) {
				return nullptr;
			}        
            return res;
#endif
    }

    void free(void * ptr, size_t size){
#if defined(_WIN32) || defined(_WIN64)
        VirtualFree(ptr, 0, MEM_RELEASE);
#else
        munmap(ptr, size);
#endif
    }
}