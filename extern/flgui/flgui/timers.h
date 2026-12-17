#include <chrono>
#include <functional>
#include <queue>
#include <vector>

#include "base_def.h"

namespace flgui {

class Timers {
   public:
    using TimerCallback = std::move_only_function<void()>;

   private:
    struct TimerTask {
        int id;              // Уникальный ID таймера
        TimeTicks trigger_time;  // Абсолютное время срабатывания (на основе SDL_GetTicks)
        TimeTicks interval;      // Интервал повторения (0, если одноразовый)
        TimerCallback callback;

        // Оператор для priority_queue (min-heap).
        // Элемент с НАИМЕНЬШИМ trigger_time всегда будет на вершине (top).
        bool operator>(const TimerTask& other) const { return trigger_time > other.trigger_time; }
    };

    std::priority_queue<TimerTask, std::vector<TimerTask>, std::greater<TimerTask>> tasks_;
    int next_id_ = 0;

   public:
    // Добавить новый таймер (возвращает его уникальный ID)
    int add(int delay_ms, bool periodic, TimerCallback cb) {
        delay_ms = ticks_from_ms(delay_ms);
        int id = ++next_id_;
        TimeTicks trigger = now_ticks() + delay_ms;
        TimeTicks interval = periodic ? delay_ms : 0;
        tasks_.push(TimerTask{id, trigger, interval, std::move(cb)});
        return id;
    }

    TimeTicks get_next_time_point(){
        if(tasks_.empty()){
            return std::numeric_limits<TimeTicks>::max();
        }
        return 0;
    }

    // Выполняет все созревшие на данный момент таймеры
    void process_all(TimeTicks now) {
        // Проверяем вершину кучи, пока там находятся просроченные таймеры
        while (!tasks_.empty() && tasks_.top().trigger_time <= now) {
            // Извлекаем задачу (перемещаем, чтобы не копировать std::function)
            TimerTask task = std::move(const_cast<TimerTask&>(tasks_.top()));
            tasks_.pop();

            // Выполняем коллбэк (строго в текущем главном потоке)
            if (task.callback) {
                task.callback();
            }

            // Если таймер периодический, рассчитываем его новое абсолютное время
            // и возвращаем обратно в очередь (сложность O(log N))
            if (task.interval > 0) {
                task.trigger_time = now + task.interval;  // Смещение вперед
                tasks_.push(std::move(task));
            }
        }
    }

    bool empty() const { return tasks_.empty(); }
};
}  // namespace flgui
