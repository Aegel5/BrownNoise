#include <functional>
#include <limits>
#include <queue>
#include <vector>

#include "base_def.h"

namespace flgui {

class Timers {
   public:
    using TimerCallback = std::move_only_function<void()>;

   private:
    struct TimerTask {
        int id;                  // Уникальный ID таймера
        TimeTicks trigger_time;  // Абсолютное время срабатывания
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
        TimeTicks delay_ticks = ticks_from_ms(delay_ms);
        int id = ++next_id_;
        TimeTicks trigger = now_ticks() + delay_ticks;
        TimeTicks interval = periodic ? delay_ticks : 0;
        tasks_.push(TimerTask{id, trigger, interval, std::move(cb)});
        return id;
    }

    // Возвращает время ближайшего срабатывания (или max, если таймеров нет)
    TimeTicks get_next_time_point() const {
        if (tasks_.empty()) {
            return std::numeric_limits<TimeTicks>::max();
        }
        return tasks_.top().trigger_time;
    }

    // Выполняет все созревшие на данный момент таймеры
    void process_all(TimeTicks now) {
        while (!tasks_.empty() && tasks_.top().trigger_time <= now) {
            TimerTask task = std::move(const_cast<TimerTask&>(tasks_.top()));
            tasks_.pop();

            if (!task.callback) {
                continue;
            }

            // Выполняем коллбэк (строго в текущем главном потоке)
            task.callback();

            // Если таймер периодический, возвращаем обратно в очередь
            if (task.interval > 0) {
                task.trigger_time = now + task.interval;
                tasks_.push(std::move(task));
            }
        }
    }

    bool empty() const { return tasks_.empty(); }
};

}  // namespace flgui
