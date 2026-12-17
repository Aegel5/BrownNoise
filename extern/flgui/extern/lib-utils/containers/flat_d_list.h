#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <deque>
#include <generator>
#include <iostream>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <assert.h>

#include "../basic_cpp.h"

template <typename T, size_t MAX_COUNT = std::numeric_limits<std::uint32_t>::max() - 1>
class flat_d_list {
    static_assert(std::is_nothrow_move_constructible_v<T>, "throwed move for T is not supported");
    static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "over-aligned types not supported");

    struct TypeSelector {
        using PointerType = std::conditional_t < MAX_COUNT < std::numeric_limits<std::uint8_t>::max(), std::uint8_t,
              std::conditional_t < MAX_COUNT < std::numeric_limits<std::uint16_t>::max(), std::uint16_t,
              std::conditional_t<
                  MAX_COUNT<std::numeric_limits<std::uint32_t>::max(),
                            std::uint32_t,
                            std::conditional_t<MAX_COUNT<std::numeric_limits<std::uint64_t>::max(), std::uint64_t, void>>>>;
    };

    using PointerType = TypeSelector::PointerType;
    static constexpr PointerType null_ptr = std::numeric_limits<PointerType>::max();
    static constexpr PointerType free_ptr = std::numeric_limits<PointerType>::max() - 1;

    struct node_slot {
        PointerType next;
        PointerType prev;
    };

    static constexpr bool inline_indexes = sizeof(node_slot) * MAX_COUNT <= 1024;

    PointerType free_head = null_ptr;
    PointerType capacity = 0;
    PointerType allocated_cnt = 0;
    PointerType head_idx = null_ptr;
    PointerType tail_idx = null_ptr;
    PointerType list_size = 0;
    std::unique_ptr<uint8_t[]> data_user;
    std::conditional_t<inline_indexes, std::array<node_slot, MAX_COUNT>, std::unique_ptr<node_slot[]>> data_nodes;
    bool have_free_slot() const { return free_head != null_ptr; }

    auto& get_slot(this auto&& self, PointerType idx) { return self.data_nodes[idx]; }
    auto& get_data(this auto&& self, PointerType idx) { return (std::launder((T*)self.data_user.get()))[idx]; } // use lanunder for strict aliasing

    bool is_live(const node_slot& s) const { return s.prev != free_ptr; }
    bool is_live(PointerType p) const { return is_live(get_slot(p)); }

    PointerType allocate_node(auto&&... args) {
        PointerType res;

        if (have_free_slot()) {
            res = free_head;
            free_head = get_slot(res).next;
        } else {
            assert(list_size == allocated_cnt);
            if (list_size == capacity) {
                reserve(capacity == 0 ? (size_t)8 : (size_t)capacity * 2);
            }
            res = list_size;
            allocated_cnt++;  // never decresed (for now)
        }

        std::construct_at(&get_data(res), FORWARD(args)...);
        
        return res;
    }

    void destruct_at(PointerType p){
        std::destroy_at(&get_data(p));
    }

    void free_node(node_slot& slot, PointerType p) {
        destruct_at(p);
        slot.prev = free_ptr;  // mark free
        slot.next = free_head;
        free_head = p;
    }

   public:
    void reserve(size_t new_cap) {
        if (new_cap <= capacity)
            return;

        auto old_cap = capacity;
        capacity = std::min((size_t)new_cap, MAX_COUNT);

        if (old_cap == capacity)
            return;

        if (!data_user) {
            if constexpr (!inline_indexes) {
                data_nodes.reset(new node_slot[capacity]);
            }

            data_user.reset(new uint8_t[capacity * sizeof(T)]);
            return;
        }

        // move nodes
        if constexpr (!inline_indexes) {
            auto new_nodes = new node_slot[capacity];
            std::memcpy(new_nodes, data_nodes.get(), allocated_cnt * sizeof(node_slot));
            data_nodes.reset(new_nodes);
        }

        auto new_mem = new uint8_t[capacity * sizeof(T)];

        T* old_mem_user = (T*)data_user.get();
        T* new_mem_user = (T*)new_mem;

        if constexpr (std::is_trivially_move_constructible_v<T>) {
            std::memcpy(new_mem, old_mem_user, allocated_cnt * sizeof(T));  // copy all we have (also free slots)
        } else {
            if (!have_free_slot()) {
                assert(list_size == allocated_cnt);
                // do optimized move when we absolutly know continues memory (99% cases)
                std::uninitialized_move(old_mem_user, old_mem_user + allocated_cnt, new_mem_user);
                for (size_t i = 0; i < list_size; ++i) {
                    std::destroy_at(&old_mem_user[i]);
                }
            } else {
                // move one-by-one.
                for (int i = 0; i < allocated_cnt; i++) {
                    auto& old_user = old_mem_user[i];
                    auto& new_user = new_mem_user[i];
                    if (is_live(i)) {
                        std::construct_at(&new_user, std::move(old_user));
                        std::destroy_at(&old_user);
                    }
                }
            }
        }

        data_user.reset(new_mem);
    }

   private:
    // LINKED LIST STUFF

    void detach_node(PointerType idx, node_slot& slot) {
        if (slot.prev != null_ptr) {
            get_slot(slot.prev).next = slot.next;
        } else {
            head_idx = slot.next;
        }

        if (slot.next != null_ptr) {
            get_slot(slot.next).prev = slot.prev;
        } else {
            tail_idx = slot.prev;
        }
    }

    void push_node_front(PointerType idx) {
        node_slot& slot = get_slot(idx);
        slot.next = head_idx;
        slot.prev = null_ptr;

        if (empty()) {
            tail_idx = idx;
        } else {
            get_slot(head_idx).prev = idx;
        }
        head_idx = idx;
    }

    void push_node_back(PointerType idx) {
        node_slot& slot = get_slot(idx);
        slot.next = null_ptr;
        slot.prev = tail_idx;

        if (empty()) {
            head_idx = idx;
        } else {
            get_slot(tail_idx).next = idx;
        }
        tail_idx = idx;
    }

   public:
    // USER INTERFACE

    class iterator {
        friend class flat_d_list;

       private:
        PointerType idx;
        iterator(PointerType index) : idx(index) {}

       public:
        iterator() : idx(null_ptr) {}

        bool is_valid() const { return idx != null_ptr; }
        bool operator==(const iterator& other) const { return idx == other.idx; }
        bool operator!=(const iterator& other) const { return idx != other.idx; }
    };

   private:
    void check_iter(iterator it) {
        // todo - check is live
        assert(it.idx < capacity);
    }

    void destruct_all() {
        if constexpr (std::is_trivially_destructible_v<T>) {
            return;
        }

        if (have_free_slot()) {
            for (int i = 0; i < allocated_cnt; i++) {
                if (is_live(i))
                    destruct_at(i);
            }
        } else {
            for (int i = 0; i < allocated_cnt; i++) {
                destruct_at(i);
            }
        }
    }

   public:
    flat_d_list() = default;
    ~flat_d_list() { destruct_all(); }

    bool empty() const { return list_size == 0; }
    size_t size() const { return list_size; }

    auto& get(this auto&& self, iterator n) { return self.get_data(n.idx); }

    iterator head() const { return iterator(head_idx); }
    iterator tail() const { return iterator(tail_idx); }
    iterator begin() const { return head(); }
    iterator end() const { return null_ptr; }

    iterator next(iterator n) const { return iterator(get_slot(n.idx).next); }
    iterator prev(iterator n) const { return iterator(get_slot(n.idx).prev); }

    void pop_back() { erase(tail()); }
    void pop_front() { erase(head()); }

    iterator emplace_back(auto&&... args) {
        if (list_size >= MAX_COUNT)
            return null_ptr;
        PointerType idx = allocate_node(FORWARD(args)...);
        push_node_back(idx);
        list_size++;
        return iterator(idx);
    }

    iterator emplace_front(auto&&... args) {
        if (list_size >= MAX_COUNT)
            return null_ptr;
        PointerType idx = allocate_node(FORWARD(args)...);
        push_node_front(idx);
        list_size++;
        return iterator(idx);
    }

    iterator emplace_before(iterator n, auto&&... args) {
        if (n == head()) {
            return emplace_front(FORWARD(args)...);
        }
        if (n == null_ptr) {
            return emplace_back(FORWARD(args)...);
        }
        std::terminate();
    }

    iterator erase(iterator n) {
        check_iter(n);
        node_slot& slot = get_slot(n.idx);
        auto next = slot.next;
        detach_node(n.idx, slot);
        list_size--;
        free_node(slot, n.idx);
        return next;
    }

    void move_to_front(iterator n) {
        check_iter(n);
        if (n.idx == head_idx)
            return;

        node_slot& slot = get_slot(n.idx);
        detach_node(n.idx, slot);
        push_node_front(n.idx);
    }

    void move_to_back(iterator n) {
        check_iter(n);
        if (n.idx == tail_idx)
            return;

        node_slot& slot = get_slot(n.idx);
        detach_node(n.idx, slot);
        push_node_back(n.idx);
    }

    void move_before(iterator n, iterator to_move) {
        check_iter(to_move);
        if (n == head()) {
            move_to_front(to_move);
            return;
        }
        if (n == null_ptr) {
            move_to_back(to_move);
            return;
        }
        std::terminate();
    }

    void clear() {
        destruct_all();
        free_head = null_ptr;
        capacity = 0;
        allocated_cnt = 0;
        head_idx = null_ptr;
        tail_idx = null_ptr;
        list_size = 0;
        data_user.reset();
        if constexpr (!inline_indexes) {
            data_nodes.reset();
        }
    }
    std::generator<T&> enum_all() {
        for (auto n = head_idx; n != null_ptr; n = get_slot(n).next) {
            co_yield get_data(n);
        }
    }
};

// ------------------------------------------------
