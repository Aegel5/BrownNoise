#pragma once

#include <atomic>

template <class T>
struct SValueRelaxed {
   private:
    std::atomic<T> value{};

   public:
    // Безопасная установка значения + уведомление потоков
    void set_notify(T newValue) {
        value.store(newValue, std::memory_order_relaxed);
        value.notify_all();  // Будим все ждущие потоки
    }

    void set(T newValue) {
        value.store(newValue, std::memory_order_relaxed);
    }

    // Тот самый продвинутый wait без мьютексов
    T wait_any_not(T forbidden) {
        T current = value.load(std::memory_order_relaxed);
        while (current == forbidden) {
            value.wait(forbidden, std::memory_order_relaxed);
            current = value.load(std::memory_order_relaxed);
        }
        return current;
    }

    // Атомарная установка значения, если текущее не равно not_override
    // Возвращает true, если новое значение установлено, и false, если уперлись в not_override
    bool set_notify_not_override(T newValue, T not_override) {
        T current = value.load(std::memory_order_relaxed);
        
        while (current != not_override) {
            if (value.compare_exchange_weak(
                    current, 
                    newValue, 
                    std::memory_order_relaxed, 
                    std::memory_order_relaxed)) 
            {
                value.notify_all();
                return true;
            }
            // Если compare_exchange_weak вернул false, он сам обновил переменную `current` 
            // актуальным значением из `value`. Цикл проверит `current != not_override` заново.
        }
        
        return false;
    }    

    T load() const { return value.load(std::memory_order_relaxed); }
    void increment() { value.fetch_add((T)1, std::memory_order_relaxed); }
    void clear() {
        value.store(0, std::memory_order_relaxed); 
    }
};