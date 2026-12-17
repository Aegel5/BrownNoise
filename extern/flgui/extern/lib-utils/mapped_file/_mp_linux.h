#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <codecvt>
#include <cwchar>
#include <iostream>
#include <locale>
#include <stdexcept>
#include <system_error>

#include "../basic_cpp.h"

class MappedFile {
    int file_descriptor_;
    void* data_;
    size_t file_size_;
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;
    MappedFile(MappedFile&&) = delete;
    MappedFile& operator=(MappedFile&&) = delete;
    void init(const char* filename) {
        // 2. Открываем файл в режиме "только чтение"
        file_descriptor_ = open(filename, O_RDONLY);
        if (file_descriptor_ == -1) {
            return;
        }

        // 3. Узнаем точный размер файла
        struct stat file_info;
        if (fstat(file_descriptor_, &file_info) == -1) {
            close(file_descriptor_);
            return;
        }
        file_size_ = file_info.st_size;

        // Если файл пустой, mmap вызовет ошибку, обрабатываем этот случай отдельно
        if (file_size_ == 0) {
            return;
        }

        // 4. Отображаем файл в память.
        // MAP_PRIVATE означает, что изменения (если бы они были) не пишутся на диск.
        data_ = mmap(nullptr, file_size_, PROT_READ, MAP_PRIVATE, file_descriptor_, 0);
        if (data_ == MAP_FAILED) {
            close(file_descriptor_);
            return;
        }

        // 5. САМЫЙ ВАЖНЫЙ ШАГ: Говорим ядру Linux не читать файл целиком заранее.
        // MADV_RANDOM полностью отключает read-ahead. Страницы будут подгружаться
        // с диска строго в момент обращения к конкретному байту памяти (on-demand).
        if (madvise(data_, file_size_, MADV_RANDOM) == -1) {
            // Ошибка madvise не критична для работы, но логируем её для отладки
            std::cerr << "Предупреждение: не удалось установить флаг MADV_RANDOM\n";
        }
    }

   public:
    explicit MappedFile(std::string_view s) {
        ASSERT_STRING_NULL_TERMINATED(s);
        init(s.data());
    }

    explicit MappedFile(const char* filename) {
        init(filename);
    }

    std::span<const uint8_t> span(){
        return {(const uint8_t*)data(), size()};
    }

    // Освобождаем все ресурсы автоматически (RAII)
    ~MappedFile() {
        if (data_ && data_ != MAP_FAILED && file_size_ > 0) {
            munmap(data_, file_size_);
        }
        if (file_descriptor_ != -1) {
            close(file_descriptor_);
        }
    }

    bool is_valid() { return data_ != nullptr; }

    // Получить указатель на данные (только для чтения)
    [[nodiscard]] void* data() const { return data_; }

    // Получить размер файла в байтах
    [[nodiscard]] size_t size() const { return file_size_; }
};
