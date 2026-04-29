/**
 * @file lfu_cache.cpp
 * @brief LFU（最不经常使用）缓存实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "lfu_cache.h"

LFUCache::LFUCache(size_t max_memory, size_t max_entries)
    : max_memory_(max_memory),
      used_memory_(0),
      max_entries_(max_entries),
      head_(nullptr),
      hits_(0),
      misses_(0),
      evicted_count_(0),
      expired_count_(0),
      total_operations_(0) {
}

LFUCache::~LFUCache() {
    flush();
}

LFUCache::FreqNode* LFUCache::get_or_create_freq_node(size_t freq) {
    FreqNode* current = head_;
    FreqNode* prev = nullptr;
    
    while (current && current->frequency < freq) {
        prev = current;
        current = current->next;
    }
    
    if (current && current->frequency == freq) {
        return current;
    }
    
    FreqNode* new_node = new FreqNode(freq);
    if (prev) {
        new_node->next = prev->next;
        new_node->prev = prev;
        if (prev->next) {
            prev->next->prev = new_node;
        }
        prev->next = new_node;
    } else {
        new_node->next = head_;
        if (head_) {
            head_->prev = new_node;
        }
        head_ = new_node;
    }
    
    return new_node;
}

void LFUCache::remove_freq_node_if_empty(FreqNode* node) {
    if (!node || !node->keys.empty()) return;
    
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        head_ = node->next;
    }
    
    if (node->next) {
        node->next->prev = node->prev;
    }
    
    delete node;
}

void LFUCache::increment_frequency(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) return;
    
    KeyInfo& info = it->second;
    FreqNode* old_node = info.freq_node;
    
    if (old_node) {
        old_node->keys.erase(info.key_iter);
    }
    
    size_t new_freq = 1;
    if (old_node) {
        new_freq = old_node->frequency + 1;
    }
    
    FreqNode* new_node = get_or_create_freq_node(new_freq);
    new_node->keys.push_back(key);
    info.freq_node = new_node;
    info.key_iter = --new_node->keys.end();
    
    if (old_node) {
        remove_freq_node_if_empty(old_node);
    }
}

void LFUCache::add_new_entry(const std::string& key, const CacheEntry& entry) {
    FreqNode* freq_node = get_or_create_freq_node(1);
    freq_node->keys.push_back(key);
    
    KeyInfo info(entry, freq_node, --freq_node->keys.end());
    cache_map_[key] = info;
    used_memory_ += entry.size;
}

std::string LFUCache::select_eviction_candidate() {
    if (!head_) return "";
    
    FreqNode* min_freq_node = head_;
    while (min_freq_node && min_freq_node->keys.empty()) {
        min_freq_node = min_freq_node->next;
    }
    
    if (!min_freq_node || min_freq_node->keys.empty()) {
        return "";
    }
    
    for (auto it = min_freq_node->keys.begin(); it != min_freq_node->keys.end(); ++it) {
        auto cache_it = cache_map_.find(*it);
        if (cache_it != cache_map_.end()) {
            if (!cache_it->second.entry.is_expired()) {
                return *it;
            }
        }
    }
    
    return min_freq_node->keys.front();
}

bool LFUCache::evict_if_needed(size_t required_size) {
    while (cache_map_.size() >= max_entries_ || 
           (required_size > 0 && used_memory_ + required_size > max_memory_)) {
        if (cache_map_.empty()) {
            return false;
        }
        
        std::string key = select_eviction_candidate();
        if (key.empty()) break;
        
        auto it = cache_map_.find(key);
        if (it == cache_map_.end()) continue;
        
        KeyInfo& info = it->second;
        
        notify_observers(CacheEvent(
            CacheEventType::EVICT,
            key,
            info.entry.value
        ));
        
        FreqNode* freq_node = info.freq_node;
        if (freq_node) {
            freq_node->keys.erase(info.key_iter);
            remove_freq_node_if_empty(freq_node);
        }
        
        used_memory_ -= info.entry.size;
        cache_map_.erase(key);
        evicted_count_++;
    }
    return true;
}

StatusCode LFUCache::set(const std::string& key, const std::string& value, int64_t ttl) {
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
        KeyInfo& info = it->second;
        
        notify_observers(CacheEvent(
            CacheEventType::SET,
            key,
            info.entry.value,
            value
        ));
        
        used_memory_ -= info.entry.size;
        info.entry.value = value;
        info.entry.ttl = ttl;
        info.entry.created_at = CacheEntry::get_current_timestamp_ms();
        info.entry.last_accessed = info.entry.created_at;
        info.entry.access_count = 1;
        info.entry.size = new_size;
        used_memory_ += new_size;
        
        increment_frequency(key);
        return StatusCode::SUCCESS;
    }
    
    if (!evict_if_needed(new_size)) {
        return StatusCode::OUT_OF_MEMORY;
    }
    
    CacheEntry entry(key, value, ttl);
    entry.size = new_size;
    add_new_entry(key, entry);
    
    notify_observers(CacheEvent(
        CacheEventType::SET,
        key,
        "",
        value
    ));
    
    return StatusCode::SUCCESS;
}

StatusCode LFUCache::get(const std::string& key, std::string& value) {
    total_operations_++;
    
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        misses_++;
        notify_observers(CacheEvent(CacheEventType::GET, key));
        return StatusCode::KEY_NOT_FOUND;
    }
    
    KeyInfo& info = it->second;
    
    if (info.entry.is_expired()) {
        notify_observers(CacheEvent(
            CacheEventType::EXPIRE,
            key,
            info.entry.value
        ));
        
        FreqNode* freq_node = info.freq_node;
        if (freq_node) {
            freq_node->keys.erase(info.key_iter);
            remove_freq_node_if_empty(freq_node);
        }
        
        used_memory_ -= info.entry.size;
        cache_map_.erase(key);
        expired_count_++;
        misses_++;
        return StatusCode::EXPIRED;
    }
    
    value = info.entry.value;
    info.entry.on_access();
    increment_frequency(key);
    hits_++;
    
    notify_observers(CacheEvent(
        CacheEventType::GET,
        key,
        "",
        value
    ));
    
    return StatusCode::SUCCESS;
}

StatusCode LFUCache::del(const std::string& key) {
    total_operations_++;
    
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    KeyInfo& info = it->second;
    
    notify_observers(CacheEvent(
        CacheEventType::DEL,
        key,
        info.entry.value
    ));
    
    FreqNode* freq_node = info.freq_node;
    if (freq_node) {
        freq_node->keys.erase(info.key_iter);
        remove_freq_node_if_empty(freq_node);
    }
    
    used_memory_ -= info.entry.size;
    cache_map_.erase(key);
    
    return StatusCode::SUCCESS;
}

bool LFUCache::exists(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return false;
    }
    
    if (it->second.entry.is_expired()) {
        return false;
    }
    
    return true;
}

size_t LFUCache::mset(const std::unordered_map<std::string, std::string>& key_values, int64_t ttl) {
    size_t count = 0;
    for (const auto& pair : key_values) {
        if (set(pair.first, pair.second, ttl) == StatusCode::SUCCESS) {
            count++;
        }
    }
    return count;
}

size_t LFUCache::mget(const std::vector<std::string>& keys,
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

StatusCode LFUCache::expire(const std::string& key, int64_t ttl) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second.entry.ttl = ttl;
    it->second.entry.created_at = CacheEntry::get_current_timestamp_ms();
    
    return StatusCode::SUCCESS;
}

int64_t LFUCache::ttl(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return -2;
    }
    
    return it->second.entry.get_remaining_ttl();
}

StatusCode LFUCache::persist(const std::string& key) {
    auto it = cache_map_.find(key);
    if (it == cache_map_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second.entry.ttl = 0;
    return StatusCode::SUCCESS;
}

std::vector<std::string> LFUCache::keys(const std::string& pattern) {
    std::vector<std::string> result;
    
    for (const auto& pair : cache_map_) {
        if (pair.second.entry.is_expired()) {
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

size_t LFUCache::count() {
    size_t valid_count = 0;
    for (const auto& pair : cache_map_) {
        if (!pair.second.entry.is_expired()) {
            valid_count++;
        }
    }
    return valid_count;
}

void LFUCache::flush() {
    notify_observers(CacheEvent(CacheEventType::FLUSH));
    
    cache_map_.clear();
    
    while (head_) {
        FreqNode* node = head_;
        head_ = head_->next;
        delete node;
    }
    
    used_memory_ = 0;
}

size_t LFUCache::get_used_memory() {
    return used_memory_;
}

size_t LFUCache::get_max_memory() {
    return max_memory_;
}

void LFUCache::set_max_memory(size_t max_memory) {
    max_memory_ = max_memory;
    evict_if_needed(0);
}

size_t LFUCache::cleanup_expired() {
    std::vector<std::string> expired_keys;
    
    for (const auto& pair : cache_map_) {
        if (pair.second.entry.is_expired()) {
            expired_keys.push_back(pair.first);
        }
    }
    
    for (const auto& key : expired_keys) {
        auto it = cache_map_.find(key);
        if (it != cache_map_.end()) {
            KeyInfo& info = it->second;
            notify_observers(CacheEvent(
                CacheEventType::EXPIRE,
                key,
                info.entry.value
            ));
            
            FreqNode* freq_node = info.freq_node;
            if (freq_node) {
                freq_node->keys.erase(info.key_iter);
                remove_freq_node_if_empty(freq_node);
            }
            
            used_memory_ -= info.entry.size;
            cache_map_.erase(key);
            expired_count_++;
        }
    }
    
    return expired_keys.size();
}

void LFUCache::add_observer(CacheObserver* observer) {
    if (observer) {
        observers_.push_back(observer);
    }
}

void LFUCache::remove_observer(CacheObserver* observer) {
    for (auto it = observers_.begin(); it != observers_.end(); ++it) {
        if (*it == observer) {
            observers_.erase(it);
            break;
        }
    }
}

void LFUCache::notify_observers(const CacheEvent& event) {
    for (auto observer : observers_) {
        observer->on_cache_event(event);
    }
}

void LFUCache::reset_stats() {
    hits_ = 0;
    misses_ = 0;
    evicted_count_ = 0;
    expired_count_ = 0;
    total_operations_ = 0;
}

std::string LFUCache::to_string() const {
    std::stringstream ss;
    ss << "LFUCache Stats:" << std::endl;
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

size_t LFUCache::get_key_count_by_freq(size_t freq) {
    FreqNode* node = head_;
    while (node) {
        if (node->frequency == freq) {
            return node->keys.size();
        }
        node = node->next;
    }
    return 0;
}

std::unordered_map<size_t, size_t> LFUCache::get_frequency_distribution() {
    std::unordered_map<size_t, size_t> result;
    
    FreqNode* node = head_;
    while (node) {
        if (!node->keys.empty()) {
            result[node->frequency] = node->keys.size();
        }
        node = node->next;
    }
    
    return result;
}
