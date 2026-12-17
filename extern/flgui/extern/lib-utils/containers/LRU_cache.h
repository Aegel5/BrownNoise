#include <exception>
#include <list>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <assert.h>

#include "flat_d_list.h"

// RAW POINTER TO DATA CAN BE INVALIDATED AFTER INSERT
// BUT ACCESS BY INTERATORS ALWAYS SAFE IF ELEMENT WAS NOT REMOVED FROM CACHE

template <typename Key, typename Value, size_t MAX_COUNT>
class LRU_cache {
    //static_assert(!std::is_convertible_v<Key, std::wstring_view>, "wstring as key not supported");

   public:
    using ListElement = std::pair<Key, Value>;

   private:
    using ListType = flat_d_list<ListElement, MAX_COUNT>;
    using ListIter = typename ListType::iterator;

    auto& get(this auto&& self, ListIter it) { return self.list.get(it); }    
    //const ListElement& get(ListIter it) const { return list.get(it); }    

    struct SmartConfig {
        using is_transparent = void;

        const LRU_cache* owner;

        const Key& get(const ListIter& k) const {
            const auto& res = owner->get(k).first;
            return res;
        }
        const auto& get(const auto& k) const {
            return k;
        }

        // --- БЛОК ХЭШИРОВАНИЯ ---
        //size_t operator()(const ListIter& k) const noexcept { return std::hash<Key>{}(get(k)); }        
        size_t operator()(const auto& k) const noexcept { 
            const auto& val = get(k);
            auto res = std::hash<TYPE_OF(val)>{}(val); 
            return res;
        }

        bool operator()(const auto& lhs, const auto& rhs) const { 
            return get(lhs) == get(rhs); 
        }

        SmartConfig(LRU_cache* c):owner(c){}
    };

    using InternalSet = std::unordered_set<ListIter, SmartConfig, SmartConfig>;
    InternalSet set;    

    ListType list;

    // void check() {
    //     std::set<Key> check;
    //     for (auto it = begin(); it != end(); it = iter_next(it)) {
    //         if (check.contains(get(it.it).first)) {
    //             auto key = get(it.it).first;
    //             int k = 0;
    //         } else {
    //             check.insert(get(it.it).first);
    //         }
    //     }
    // }

    std::pair<Value*, bool> ensure_position(auto&& key, ListIter target_pos) {
        assert(list.size() == set.size());

        if constexpr (_is_debug() && !std::is_same_v<Key, TYPE_OF(key)>) {
            // sometime check hash compatibilites
            static int64_t cnt = 0;
            if((cnt++ % 100) == 0){
                assert(std::hash<Key>{}(static_cast<Key>(key)) == std::hash<TYPE_OF(key)>{}(key));
            }
        }


        auto set_it = set.find(key);

        if (set_it != set.end()) {
            // Элемент НАЙДЕН: перемещаем ноду в нужную позицию
            auto it = *set_it;
            list.move_before(target_pos, it);
            return {&get(it).second, false};
        }

        // 3. Элемент НЕ НАЙДЕН: требуется добавление
        ListIter it;
        if (list.size() >= MAX_COUNT) {
            // we have CUP for elements
            // reuse element from tail, also reuse map node.
            it = list.tail();
            auto node_handle = set.extract(it);            
            
            // change key
            list.move_before(target_pos, it);              // move element on needed pos
            get(it) = ListElement{FORWARD(key), Value{}};  // recreate on exist memory

            // reinsert to rehash new key
            node_handle.value() = it;
            set.insert(std::move(node_handle));
        } else {
            // обычное добавление
            it = list.emplace_before(target_pos, FORWARD(key), Value{});
            set.insert(it);
        }

        return {&get(it).second, true};
    }

   public:
    // ------------------------------ BASE API

    LRU_cache():set(0, SmartConfig(this), SmartConfig(this)){}
    LRU_cache(size_t capacity):LRU_cache(){
        reserve(capacity);
    }

    Value* ensure_in_front(auto&& key) { return ensure_position(FORWARD(key), list.begin()).first; }
    [[nodiscard]] std::pair<Value*, bool> ensure_in_front2(auto&& key) { return ensure_position(FORWARD(key), list.begin()); }

    Value* ensure_in_back(auto&& key) { return ensure_position(FORWARD(key), list.end()).first; }

    // can return nullptr!
    Value* get_or_nullptr(const auto& key){
        auto set_it = set.find(key);
        if (set_it == set.end()) return nullptr;
        auto it = *set_it;
        return &get(it).second;
    }

    size_t size() const noexcept { return list.size(); }

    void clear() noexcept {
        set.clear();
        list.clear();
    }

    void reserve(size_t size) {
        set.reserve(size);
        list.reserve(size);
    }

    // ------------------------------------- iteration

    class Iterator {
        friend LRU_cache;
        ListIter it;

       public:
        Iterator(ListIter _it) : it(_it) {}
        // auto& get() { return *it; }
        bool operator!=(const Iterator& other) const { return it != other.it; }
        bool operator==(const Iterator& other) const { return it == other.it; }
    };

    Iterator begin(this auto&& self) { return Iterator{self.list.begin()}; }
    Iterator end(this auto&& self) { return Iterator{self.list.end()}; }
    Iterator iter_next(Iterator it) { return list.next(it.it); }
    auto& iter_get(Iterator it) { return get(it.it); }
    void iter_remove(Iterator it) {
        set.erase(it.it);
        list.erase(it.it);
        assert(set.size() == list.size());
    }

    std::generator<ListElement&> enum_front_to_back() {
        for (auto it = begin(); it != end(); it = iter_next(it)) {
            co_yield iter_get(it);
        }
    }
    bool empty() const noexcept {
        return set.empty();
    }
};
