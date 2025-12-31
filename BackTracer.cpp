#include "BackTracer.h"

#include <utility>
#include <mutex>
#include <unordered_map>
#include <list>
#include <pthread.h>

namespace BackTracer {

template<typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(int capacity) : capacity_(capacity) {}

    std::optional<Value> get(const Key& key) {
        auto it = map_.find(key);
        if (it == map_.end()) {
            return std::nullopt;
        }
        cache_.splice(cache_.begin(), cache_, it->second);
        return it->second->second;
    }

    void put(const Key& key, const Value& value) {
        auto it = map_.find(key);
        if (it != map_.end()) {
            cache_.splice(cache_.begin(), cache_, it->second);
            it->second->second = value;
        } else {
            if (cache_.size() == capacity_) {
                map_.erase(cache_.back().first);
                cache_.pop_back();
            }
            cache_.emplace_front(key, value);
            map_[key] = cache_.begin();
        }
    }

private:
    int capacity_;
    std::list<std::pair<Key, Value>> cache_;
    std::unordered_map<Key, typename std::list<std::pair<Key, Value>>::iterator> map_;
};

std::string Trim(const std::string& str)
{
    size_t pos = str.find_last_of("/");
    if (pos != std::string::npos) {
        return str.substr(pos + 1);
    }
    return str;
}

void Trace(int32_t max_depth, bool use_cache, const tracer_callback_t& callback)
{
    static std::mutex g_mutex;
    static LRUCache<uintptr_t, Dl_info> g_cache(256);

    uintptr_t fp = 0;
    int32_t depth = 0;
    void* stack_base = nullptr;
    size_t stack_size = 0;
    uintptr_t stack_top = UINTPTR_MAX;

    constexpr auto Strip = [](uintptr_t address) -> uintptr_t {
        return address & 0x7fffffffff;
    };

    constexpr auto IsValid = [](uintptr_t address) -> bool {
        return address >= 0x10000000 && address <= 0x7fffffffff && (address & 0x3) == 0;
    };

#ifdef __APPLE__
    stack_base = pthread_get_stackaddr_np(pthread_self());
    stack_size = pthread_get_stacksize_np(pthread_self());
    stack_top = (uintptr_t)stack_base;
    stack_base = (void*)((uintptr_t)stack_base - stack_size);
#else
    pthread_attr_t attr;
    if (pthread_getattr_np(pthread_self(), &attr) == 0) {
        pthread_attr_getstack(&attr, &stack_base, &stack_size);
        stack_top = (uintptr_t)stack_base + stack_size;
        pthread_attr_destroy(&attr);
    }
#endif

    asm volatile ("ldr %0, [x29];" : "=r" (fp));

    std::lock_guard<std::mutex> lock(g_mutex);

    while (true) {
        fp = Strip(fp);

        if (!IsValid(fp)) {
            break;
        }
        if (fp < (uintptr_t)stack_base || fp > stack_top) {
            break;
        }

        uintptr_t lr = Strip(*(uintptr_t*)(fp + 0x8));

        if (!IsValid(lr)) {
            break;
        }

        const uint32_t insn = *(uint32_t*)(lr - 0x4);
        if ((insn & 0xfc000000) == 0x94000000) {
            /* BL <imm26> */
        } else if ((insn & 0xfffffc1f) == 0xd63f0000) {
            /* BLR <reg> */
        } else if ((insn & 0xfffffc1f) == 0xd63f081f) {
            /* BLRAAZ <reg> */
        } else {
            break;
        }

        Dl_info dl_info{};
        if (use_cache) {
            if (auto cached = g_cache.get(lr); cached.has_value()) {
                dl_info = cached.value();
            } else {
                if (dladdr((const void*)lr, &dl_info)) {
                    g_cache.put(lr, dl_info);
                }
            }
        } else {
            dladdr((const void*)lr, &dl_info);
        }

        if (callback != nullptr) {
            callback({ fp, lr, dl_info, depth });
        }

        depth++;
        if (depth > max_depth) {
            break;
        }

        fp = *(uintptr_t*)fp;
    }
}

__attribute__((always_inline))
void Trace(const tracer_callback_t& callback)
{
    Trace(128, true, callback);
}

}
