/**
 * @file lru_cache.cpp
 * @brief LRU（最近最少使用）缓存实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "lru_cache.h"

LRUCache::LRUCache(size_t max_memory, size_t max_entries)
    : max_memory_(max_memory),
      used_memory_(0),
      max_entries_(max_entries),
      head_(nullptr),
      tail_(nullptr),
      hits_(0),
      misses_(0),
      evicted_count_(0),
      expired_count_(0),
      total_operations_(0) {
}

LRUCache::~LRUCache() {
    flush();
}

void LRUCache::move_to_head(ListNode* node) {
    if (node == head_) return;
    
    remove_node(node);
    add_to_head(node);
}

void LRUCache::remove_node(ListNode* node) {
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        head_ = node->next;
    }
    
    if (node->next) {
        node->next->prev = node->prev;
    } else {
        tail_ = node->prev;
    }
}

void LRUCache::add_to_head(ListNode* node) {
    node->prev = nullptr;
    node->next = head_;
    
    if (head_) {
        head_->prev = node;
    }
    head_ = node;
    
    if (!tail_) {
        tail_ = node;
    }
}

LRUCache::ListNode* LRUCache::remove_tail() {
    if (!tail_) return nullptr;
    
    ListNode* node = tail_;
    remove_node(node);
    return node;
}

bool LRUCache::is_full(size_t additional_size) const {
    if (cache_map_.size() >= max_entries_) return true;
    if (used_memory_ + additional_size > max_memory_) return true;
    return false;
}

bool LRUCache::evict_if_needed(size_t required_size) {
    while (is_full(required_size)) {
        if (cache_map_.empty()) {
            return false;
        }
        
        ListNode* node = remove_tail();
        if (!node) break;
        
        notify_observers(CacheEvent(
            CacheEventType::EVICT,
            node->key,
            node->entry.value
        ));
        
        used_memory_ -= node->entry.size;
        cache_map_.erase(node->key);
        delete node;
        evicted_count_++;
    }
    return true;
}

StatusCode LRUCache::set(const std::string& key, const std::string& value, int64_t ttl) {
    total_operations_++;
    
    if (key.empty() || key.length() > MAX_KEY_LENGTH) {
        return StatusCode::INVALID_ARGUMENT;
    }
    if (value.length() > MAX_VALUE_LENGTH) {
        return StatusCode::INVALID_ARGUMENT;
    }
    
    size_t new_size = key.size() + value.size();
    
    auto it = cache_map_.find(key);
    if (it != cache_map_.end()) {
        ListNode* node = it->second;
        
        notify_observers(CacheEvent(
            CacheEventType::SET,
            key,
            node->entry.value,
            value
        ));
        
        used_memory_ -= node->entry.size;
        node->entry.value = value;
        node->entry.ttl = ttl;
        node->entry.created_at = CacheEntry::get_current_timestamp_ms();
        node->entry.last_accessed = node->entry.created_at;
        node->entry.access_count = 1;
        node->entry.size = new_size;
        used_memory_ += new_size;
        
        move_to_head(node);
        return StatusCode::SUCCESS;
    }
    
    if (!evict_if_needed(new_size)) {
        return StatusCode::OUT_OF_MEMORY;
    }
    
    CacheEntry entry(key, value, ttl);
    entry.size = new_size;
    
    ListNode* node = new ListNode(key, entry);
    add_to_head(node);
    cache_map_[key] = node;
    used_memory_ += new_size;
    
    notify_observers(CacheEvent(
        CacheEventType::SET,
        key,
        "",
        value
    ));
    
    return StatusCode::SUCCESS;
}

StatusCode LRUCache::get(const std::string& key, std::string& value) {
    total_operations_++;
    
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        misses_++;
        notify_observers(CacheEvent(CacheEventType::GET, key));
        return StatusCode::KEY_NOT_FOUND;
    }
    
    ListNode* node = it->second;
    
    if (node->entry.is_expired()) {
        notify_observers(CacheEvent(
            CacheEventType::EXPIRE,
            key,
            node->entry.value
        ));
        
        remove_node(node);
        used_memory_ -= node->entry.size;
        cache_map_.erase(key);
        delete node;
        expired_count_++;
        misses_++;
        return StatusCode::EXPIRED;
    }
    
    value = node->entry.value;
    node->entry.on_access();
    move_to_head(node);
    hits_++;
    
    notify_observers(CacheEvent(
        CacheEventType::GET,
        key,
        "",
        value
    ));
    
    return StatusCode::SUCCESS;
}

StatusCode LRUCache::del(const std::string& key) {
    total_operations_++;
    
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    ListNode* node = it->second;
    
    notify_observers(CacheEvent(
        CacheEventType::DEL,
        key,
        node->entry.value
    ));
    
    remove_node(node);
    used_memory_ -= node->entry.size;
    cache_map_.erase(key);
    delete node;
    
    return StatusCode::SUCCESS;
}

bool LRUCache::exists(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return false;
    }
    
    if (it->second->entry.is_expired()) {
        return false;
    }
    
    return true;
}

size_t LRUCache::mset(const std::unordered_map<std::string, std::string>& key_values, int64_t ttl) {
    size_t count = 0;
    for (const auto& pair : key_values) {
        if (set(pair.first, pair.second, ttl) == StatusCode::SUCCESS) {
            count++;
        }
    }
    return count;
}

size_t LRUCache::mget(const std::vector<std::string>& keys,
                       std::unordered_map<std::string, std::string>& values) {
    size_t count = 0;
    values.clear();
    std::string value;
    for (const auto& key : keys) {
        if (get(key, value) == StatusCode::SUCCESS) {
            values[key] = value;
            count++;
        }
    }
    return count;
}

StatusCode LRUCache::expire(const std::string& key, int64_t ttl) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second->entry.ttl = ttl;
    it->second->entry.created_at = CacheEntry::get_current_timestamp_ms();
    
    return StatusCode::SUCCESS;
}

int64_t LRUCache::ttl(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return -2;
    }
    
    return it->second->entry.get_remaining_ttl();
}

StatusCode LRUCache::persist(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second->entry.ttl = 0;
    return StatusCode::SUCCESS;
}

std::vector<std::string> LRUCache::keys(const std::string& pattern) {
    std::vector<std::string> result;
    
    for (const auto& pair : cache_map_) {
        if (pair.second->entry.is_expired()) {
            continue;
        }
        
        if (pattern == "*" || pattern.empty()) {
            result.push_back(pair.first);
        } else {
            if (pair.first.find(pattern) != std::string::npos) {
                result.push_back(pair.first);
            }
        }
    }
    
    return result;
}

size_t LRUCache::count() {
    size_t valid_count = 0;
    for (const auto& pair : cache_map_) {
        if (!pair.second->entry.is_expired()) {
            valid_count++;
        }
    }
    return valid_count;
}

void LRUCache::flush() {
    notify_observers(CacheEvent(CacheEventType::FLUSH));
    
    while (head_) {
        ListNode* node = head_;
        head_ = head_->next;
        delete node;
    }
    tail_ = nullptr;
    cache_map_.clear();
    used_memory_ = 0;
}

size_t LRUCache::get_used_memory() {
    return used_memory_;
}

size_t LRUCache::get_max_memory() {
    return max_memory_;
}

void LRUCache::set_max_memory(size_t max_memory) {
    max_memory_ = max_memory;
    evict_if_needed(0);
}

size_t LRUCache::cleanup_expired() {
    std::vector<std::string> expired_keys;
    
    for (const auto& pair : cache_map_) {
        if (pair.second->entry.is_expired()) {
            expired_keys.push_back(pair.first);
        }
    }
    
    for (const auto& key : expired_keys) {
        auto it = cache_map_.find(key);
        if (it != cache_map_.end()) {
            ListNode* node = it->second;
            notify_observers(CacheEvent(
                CacheEventType::EXPIRE,
                key,
                node->entry.value
            ));
            remove_node(node);
            used_memory_ -= node->entry.size;
            cache_map_.erase(key);
            delete node;
            expired_count_++;
        }
    }
    
    return expired_keys.size();
}

void LRUCache::add_observer(CacheObserver* observer) {
    if (observer) {
        observers_.push_back(observer);
    }
}

void LRUCache::remove_observer(CacheObserver* observer) {
    for (auto it = observers_.begin(); it != observers_.end(); ++it) {
        if (*it == observer) {
            observers_.erase(it);
            break;
        }
    }
}

void LRUCache::notify_observers(const CacheEvent& event) {
    for (auto observer : observers_) {
        observer->on_cache_event(event);
    }
}

void LRUCache::reset_stats() {
    hits_ = 0;
    misses_ = 0;
    evicted_count_ = 0;
    expired_count_ = 0;
    total_operations_ = 0;
}

std::string LRUCache::to_string() const {
    std::stringstream ss;
    ss << "LRUCache Stats:" << std::endl;
    ss << "  Entries: " << cache_map_.size() << "/" << max_entries_ << std::endl;
    ss << "  Memory: " << used_memory_ << "/" << max_memory_ << " bytes" << std::endl;
    ss << "  Hits: " << hits_ << std::endl;
    ss << "  Misses: " << misses_ << std::endl;
    ss << "  Hit Rate: " << std::fixed << std::setprecision(2) 
       << (get_hit_rate() * 100) << "%" << std::endl;
    ss << "  Evicted: " << evicted_count_ << std::endl;
    ss << "  Expired: " << expired_count_ << std::endl;
    ss << "  Total Operations: " << total_operations_ << std::endl;
    return ss.str();
}

void LRUCache::debug_dump() const {
    std::cout << "=== LRU Cache Dump ===" << std::endl;
    std::cout << "Entries: " << cache_map_.size() << std::endl;
    std::cout << "Memory: " << used_memory_ << " bytes" << std::endl;
    std::cout << "Order (MRU to LRU):" << std::endl;
    
    ListNode* node = head_;
    int i = 0;
    while (node) {
        std::cout << "  [" << i << "] key=" << node->key 
                  << ", access_count=" << node->entry.access_count
                  << ", expired=" << (node->entry.is_expired() ? "yes" : "no")
                  << std::endl;
        node = node->next;
        i++;
    }
}

std::vector<std::string> LRUCache::get_recent_keys(size_t count) {
    std::vector<std::string> result;
    ListNode* node = head_;
    
    while (node && result.size() < count) {
        if (!node->entry.is_expired()) {
            result.push_back(node->key);
        }
        node = node->next;
    }
    
    return result;
}
