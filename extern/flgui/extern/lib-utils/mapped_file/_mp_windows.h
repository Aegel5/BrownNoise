#include <span>

#include <windows.h>

class MappedFile {
   public:
    explicit MappedFile(const wchar_t* filename);
    explicit MappedFile(string_view filename);

    // RAII: cleanup handles and unmap view on destruction
    ~MappedFile();

    // for debug
    size_t get_resident_size() const;

    // Accessors
    const void* data() const { return base_ptr; }
    size_t size() const { return file_size; }
    std::span<const uint8_t> span() const { return {static_cast<const uint8_t*>(data()), size()}; }
    bool is_valid() const { return base_ptr != nullptr; }

    // Disable copy to prevent double-freeing handles
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

   private:
    HANDLE hFile = INVALID_HANDLE_VALUE;
    HANDLE hMap = nullptr;
    void* base_ptr = nullptr;
    size_t file_size = 0;
};
