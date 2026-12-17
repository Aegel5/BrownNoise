#pragma once

#include <atomic>

class 
//alignas(std::hardware_destructive_interference_size) 
OneWayRelaxedFlag {
private:
    std::atomic_bool flag_{false};

public:
    OneWayRelaxedFlag() = default;

    // Запрещаем копирование и перемещение, так как внутри std::atomic
    OneWayRelaxedFlag(const OneWayRelaxedFlag&) = delete;
    OneWayRelaxedFlag& operator=(const OneWayRelaxedFlag&) = delete;

    // работает из любого потока
    void fire() {
        // Сначала проверяем локально (relaxed), чтобы лишний раз 
        // не гонять кэш-линию в эксклюзивный статус записи
        if (!flag_.load(std::memory_order_relaxed)) {
            flag_.store(true, std::memory_order_relaxed);
        }
    }

    
    bool is_fired() const {
        return flag_.load(std::memory_order_relaxed);
    }

    // Удобный оператор приведения к bool для использования в `while (!cancel)`
    operator bool() const {
        return is_fired();
    }
};