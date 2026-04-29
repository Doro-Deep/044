/**
 * @file thread_safe_cache.cpp
 * @brief 线程安全缓存实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "thread_safe_cache.h"

ThreadSafeCache::ThreadSafeCache(EvictionPolicy policy,
                                   size_t max_memory,
                                   size_t max_entries,
                                   bool enable_cleanup_thread,
                                   int64_t cleanup_interval_ms)
    : running_(false),
      cleanup_interval_ms_(cleanup_interval_ms),
      concurrent_reads_(0),
      concurrent_writes_(0),
      total_concurrent_reads_(0),
      total_concurrent_writes_(0) {
    
    switch (policy) {
        case EvictionPolicy::LFU:
            cache_ = std::make_unique<LFUCache>(max_memory, max_entries);
            stats_ = dynamic_cast<CacheStatsInterface*>(cache_.get());
            break;
        case EvictionPolicy::LRU:
        default:
            cache_ = std::make_unique<LRUCache>(max_memory, max_entries);
            stats_ = dynamic_cast<CacheStatsInterface*>(cache_.get());
            break;
    }
    
    if (enable_cleanup_thread) {
        start_cleanup_thread();
    }
}

ThreadSafeCache::~ThreadSafeCache() {
    stop_cleanup_thread();
}

void ThreadSafeCache::cleanup_loop() {
    while (running_) {
        std::unique_lock<std::mutex> lock(cv_mutex_);
        cv_.wait_for(lock, std::chrono::milliseconds(cleanup_interval_ms_),
                     [this]() { return !running_; });
        
        if (!running_) break;
        
        {
            std::unique_lock<std::shared_mutex> write_lock(mutex_);
            cache_->cleanup_expired();
        }
    }
}

void ThreadSafeCache::start_cleanup_thread() {
    if (running_) return;
    
    running_ = true;
    cleanup_thread_ = std::make_unique<std::thread>(&ThreadSafeCache::cleanup_loop, this);
}

void ThreadSafeCache::stop_cleanup_thread() {
    if (!running_) return;
    
    running_ = false;
    cv_.notify_all();
    
    if (cleanup_thread_ && cleanup_thread_->joinable()) {
        cleanup_thread_->join();
    }
    cleanup_thread_.reset();
}

void ThreadSafeCache::trigger_cleanup() {
    cv_.notify_all();
}

StatusCode ThreadSafeCache::set(const std::string& key, const std::string& value, int64_t ttl) {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    StatusCode result = cache_->set(key, value, ttl);
    
    concurrent_writes_--;
    return result;
}

StatusCode ThreadSafeCache::get(const std::string& key, std::string& value) {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    StatusCode result = cache_->get(key, value);
    
    concurrent_reads_--;
    return result;
}

StatusCode ThreadSafeCache::del(const std::string& key) {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    StatusCode result = cache_->del(key);
    
    concurrent_writes_--;
    return result;
}

bool ThreadSafeCache::exists(const std::string& key) {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    bool result = cache_->exists(key);
    
    concurrent_reads_--;
    return result;
}

size_t ThreadSafeCache::mset(const std::unordered_map<std::string, std::string>& key_values, int64_t ttl) {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    size_t result = cache_->mset(key_values, ttl);
    
    concurrent_writes_--;
    return result;
}

size_t ThreadSafeCache::mget(const std::vector<std::string>& keys,
                               std::unordered_map<std::string, std::string>& values) {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    size_t result = cache_->mget(keys, values);
    
    concurrent_reads_--;
    return result;
}

StatusCode ThreadSafeCache::expire(const std::string& key, int64_t ttl) {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    StatusCode result = cache_->expire(key, ttl);
    
    concurrent_writes_--;
    return result;
}

int64_t ThreadSafeCache::ttl(const std::string& key) {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    int64_t result = cache_->ttl(key);
    
    concurrent_reads_--;
    return result;
}

StatusCode ThreadSafeCache::persist(const std::string& key) {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    StatusCode result = cache_->persist(key);
    
    concurrent_writes_--;
    return result;
}

std::vector<std::string> ThreadSafeCache::keys(const std::string& pattern) {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    std::vector<std::string> result = cache_->keys(pattern);
    
    concurrent_reads_--;
    return result;
}

size_t ThreadSafeCache::count() {
    concurrent_reads_++;
    total_concurrent_reads_++;
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    size_t result = cache_->count();
    
    concurrent_reads_--;
    return result;
}

void ThreadSafeCache::flush() {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    cache_->flush();
    
    concurrent_writes_--;
}

size_t ThreadSafeCache::get_used_memory() {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return cache_->get_used_memory();
}

size_t ThreadSafeCache::get_max_memory() {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return cache_->get_max_memory();
}

void ThreadSafeCache::set_max_memory(size_t max_memory) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    cache_->set_max_memory(max_memory);
}

size_t ThreadSafeCache::cleanup_expired() {
    concurrent_writes_++;
    total_concurrent_writes_++;
    
    std::unique_lock<std::shared_mutex> lock(mutex_);
    size_t result = cache_->cleanup_expired();
    
    concurrent_writes_--;
    return result;
}

void ThreadSafeCache::add_observer(CacheObserver* observer) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    cache_->add_observer(observer);
}

void ThreadSafeCache::remove_observer(CacheObserver* observer) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    cache_->remove_observer(observer);
}

void ThreadSafeCache::notify_observers(const CacheEvent& event) {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    cache_->notify_observers(event);
}

size_t ThreadSafeCache::get_hits() const {
    if (stats_) {
        return stats_->get_hits();
    }
    return 0;
}

size_t ThreadSafeCache::get_misses() const {
    if (stats_) {
        return stats_->get_misses();
    }
    return 0;
}

double ThreadSafeCache::get_hit_rate() const {
    if (stats_) {
        return stats_->get_hit_rate();
    }
    return 0.0;
}

size_t ThreadSafeCache::get_evicted_count() const {
    if (stats_) {
        return stats_->get_evicted_count();
    }
    return 0;
}

size_t ThreadSafeCache::get_expired_count() const {
    if (stats_) {
        return stats_->get_expired_count();
    }
    return 0;
}

size_t ThreadSafeCache::get_total_operations() const {
    if (stats_) {
        return stats_->get_total_operations();
    }
    return 0;
}

void ThreadSafeCache::reset_stats() {
    if (stats_) {
        stats_->reset_stats();
    }
}

std::string ThreadSafeCache::to_string() const {
    if (stats_) {
        return stats_->to_string();
    }
    return "ThreadSafeCache (no stats available)";
}

// ==================== ShardedCache 实现 ====================

ShardedCache::ShardedCache(size_t shard_count,
                             EvictionPolicy policy,
                             size_t max_memory,
                             size_t max_entries)
    : shard_count_(shard_count) {
    
    shards_.reserve(shard_count);
    for (size_t i = 0; i < shard_count; ++i) {
        shards_.push_back(std::make_unique<ThreadSafeCache>(
            policy, max_memory, max_entries, false, 1000
        ));
    }
}

StatusCode ShardedCache::set(const std::string& key, const std::string& value, int64_t ttl) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->set(key, value, ttl);
}

StatusCode ShardedCache::get(const std::string& key, std::string& value) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->get(key, value);
}

StatusCode ShardedCache::del(const std::string& key) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->del(key);
}

bool ShardedCache::exists(const std::string& key) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->exists(key);
}

size_t ShardedCache::mset(const std::unordered_map<std::string, std::string>& key_values, int64_t ttl) {
    std::unordered_map<size_t, std::unordered_map<std::string, std::string>> shard_data;
    
    for (const auto& pair : key_values) {
        size_t idx = get_shard_index(pair.first);
        shard_data[idx][pair.first] = pair.second;
    }
    
    size_t total = 0;
    for (auto& pair : shard_data) {
        total += shards_[pair.first]->mset(pair.second, ttl);
    }
    return total;
}

size_t ShardedCache::mget(const std::vector<std::string>& keys,
                            std::unordered_map<std::string, std::string>& values) {
    std::unordered_map<size_t, std::vector<std::string>> shard_keys;
    
    for (const auto& key : keys) {
        size_t idx = get_shard_index(key);
        shard_keys[idx].push_back(key);
    }
    
    values.clear();
    size_t total = 0;
    for (auto& pair : shard_keys) {
        std::unordered_map<std::string, std::string> shard_values;
        total += shards_[pair.first]->mget(pair.second, shard_values);
        values.insert(shard_values.begin(), shard_values.end());
    }
    return total;
}

StatusCode ShardedCache::expire(const std::string& key, int64_t ttl) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->expire(key, ttl);
}

int64_t ShardedCache::ttl(const std::string& key) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->ttl(key);
}

StatusCode ShardedCache::persist(const std::string& key) {
    size_t idx = get_shard_index(key);
    return shards_[idx]->persist(key);
}

std::vector<std::string> ShardedCache::keys(const std::string& pattern) {
    std::vector<std::string> result;
    
    for (auto& shard : shards_) {
        auto shard_keys = shard->keys(pattern);
        result.insert(result.end(), shard_keys.begin(), shard_keys.end());
    }
    
    return result;
}

size_t ShardedCache::count() {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->count();
    }
    return total;
}

void ShardedCache::flush() {
    for (auto& shard : shards_) {
        shard->flush();
    }
}

size_t ShardedCache::get_used_memory() {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_used_memory();
    }
    return total;
}

size_t ShardedCache::get_max_memory() {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_max_memory();
    }
    return total;
}

void ShardedCache::set_max_memory(size_t max_memory) {
    size_t per_shard = max_memory / shard_count_;
    for (auto& shard : shards_) {
        shard->set_max_memory(per_shard);
    }
}

size_t ShardedCache::cleanup_expired() {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->cleanup_expired();
    }
    return total;
}

void ShardedCache::add_observer(CacheObserver* observer) {
    for (auto& shard : shards_) {
        shard->add_observer(observer);
    }
}

void ShardedCache::remove_observer(CacheObserver* observer) {
    for (auto& shard : shards_) {
        shard->remove_observer(observer);
    }
}

void ShardedCache::notify_observers(const CacheEvent& event) {
    // 分片缓存不直接广播事件，每个分片自己管理
}

size_t ShardedCache::get_hits() const {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_hits();
    }
    return total;
}

size_t ShardedCache::get_misses() const {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_misses();
    }
    return total;
}

double ShardedCache::get_hit_rate() const {
    size_t hits = get_hits();
    size_t total = hits + get_misses();
    return total == 0 ? 0.0 : static_cast<double>(hits) / total;
}

size_t ShardedCache::get_evicted_count() const {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_evicted_count();
    }
    return total;
}

size_t ShardedCache::get_expired_count() const {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_expired_count();
    }
    return total;
}

size_t ShardedCache::get_total_operations() const {
    size_t total = 0;
    for (auto& shard : shards_) {
        total += shard->get_total_operations();
    }
    return total;
}

void ShardedCache::reset_stats() {
    for (auto& shard : shards_) {
        shard->reset_stats();
    }
}

std::string ShardedCache::to_string() const {
    std::stringstream ss;
    ss << "ShardedCache Stats:" << std::endl;
    ss << "  Shards: " << shard_count_ << std::endl;
    ss << "  Total Entries: " << const_cast<ShardedCache*>(this)->count() << std::endl;
    ss << "  Total Memory: " << const_cast<ShardedCache*>(this)->get_used_memory() << " bytes" << std::endl;
    ss << "  Hits: " << get_hits() << std::endl;
    ss << "  Misses: " << get_misses() << std::endl;
    ss << "  Hit Rate: " << std::fixed << std::setprecision(2) 
       << (get_hit_rate() * 100) << "%" << std::endl;
    return ss.str();
}

std::string ShardedCache::get_shard_stats(size_t index) const {
    if (index >= shard_count_) {
        return "Invalid shard index";
    }
    return shards_[index]->to_string();
}
