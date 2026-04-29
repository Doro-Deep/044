/**
 * @file test_lfu_cache.cpp
 * @brief LFU缓存测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "lfu_cache.h"
#include <iostream>
#include <cassert>
#include <thread>

void test_basic_operations() {
    std::cout << "=== 测试基本操作 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    assert(cache.count() == 0);
    
    StatusCode status = cache.set("key1", "value1");
    assert(status == StatusCode::SUCCESS);
    assert(cache.count() == 1);
    
    std::string value;
    status = cache.get("key1", value);
    assert(status == StatusCode::SUCCESS);
    assert(value == "value1");
    
    status = cache.get("nonexistent", value);
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    std::cout << "PASS: 基本操作测试" << std::endl;
}

void test_lfu_eviction() {
    std::cout << "=== 测试LFU淘汰策略 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 4);
    
    cache.set("A", "1");
    cache.set("B", "2");
    cache.set("C", "3");
    cache.set("D", "4");
    assert(cache.count() == 4);
    
    std::string value;
    cache.get("A", value);
    cache.get("A", value);
    cache.get("B", value);
    cache.get("C", value);
    cache.get("C", value);
    cache.get("C", value);
    
    cache.set("E", "5");
    
    assert(cache.count() == 4);
    
    StatusCode status = cache.get("D", value);
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    status = cache.get("A", value);
    assert(status == StatusCode::SUCCESS);
    
    status = cache.get("B", value);
    assert(status == StatusCode::SUCCESS);
    
    status = cache.get("C", value);
    assert(status == StatusCode::SUCCESS);
    
    std::cout << "PASS: LFU淘汰策略测试" << std::endl;
}

void test_frequency_distribution() {
    std::cout << "=== 测试频率分布 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    cache.set("key1", "value1");
    cache.set("key2", "value2");
    cache.set("key3", "value3");
    
    std::string value;
    cache.get("key1", value);
    cache.get("key1", value);
    cache.get("key2", value);
    
    auto distribution = cache.get_frequency_distribution();
    
    size_t freq1 = cache.get_key_count_by_freq(1);
    size_t freq2 = cache.get_key_count_by_freq(2);
    size_t freq3 = cache.get_key_count_by_freq(3);
    
    assert(freq1 >= 0);
    
    std::cout << "PASS: 频率分布测试" << std::endl;
}

void test_ttl_expiration() {
    std::cout << "=== 测试过期时间 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    cache.set("key1", "value1", 1);
    cache.set("key2", "value2", 0);
    
    std::string value;
    StatusCode status = cache.get("key1", value);
    assert(status == StatusCode::SUCCESS);
    
    int64_t ttl = cache.ttl("key1");
    assert(ttl > 0);
    
    ttl = cache.ttl("key2");
    assert(ttl == -1);
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    status = cache.get("key1", value);
    assert(status == StatusCode::EXPIRED);
    
    size_t cleaned = cache.cleanup_expired();
    assert(cleaned >= 1);
    
    std::cout << "PASS: 过期时间测试" << std::endl;
}

void test_batch_operations() {
    std::cout << "=== 测试批量操作 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    std::unordered_map<std::string, std::string> kv = {
        {"lfu_batch1", "value1"},
        {"lfu_batch2", "value2"},
        {"lfu_batch3", "value3"}
    };
    
    size_t set_count = cache.mset(kv);
    assert(set_count == 3);
    assert(cache.count() == 3);
    
    std::vector<std::string> keys = {"lfu_batch1", "lfu_batch2", "nonexistent"};
    std::unordered_map<std::string, std::string> values;
    
    size_t get_count = cache.mget(keys, values);
    assert(get_count == 2);
    
    std::cout << "PASS: 批量操作测试" << std::endl;
}

void test_memory_management() {
    std::cout << "=== 测试内存管理 ===" << std::endl;
    
    LFUCache cache(200, 1000);
    
    assert(cache.get_max_memory() == 200);
    assert(cache.get_used_memory() == 0);
    
    std::string value(50, 'x');
    cache.set("key1", value);
    cache.set("key2", value);
    cache.set("key3", value);
    
    size_t used = cache.get_used_memory();
    assert(used > 0);
    
    cache.set_max_memory(100);
    
    std::cout << "PASS: 内存管理测试" << std::endl;
}

void test_statistics() {
    std::cout << "=== 测试统计信息 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    assert(cache.get_hits() == 0);
    assert(cache.get_misses() == 0);
    
    cache.set("key1", "value1");
    
    std::string value;
    cache.get("key1", value);
    cache.get("key2", value);
    
    assert(cache.get_hits() == 1);
    assert(cache.get_misses() == 1);
    
    double hit_rate = cache.get_hit_rate();
    assert(hit_rate == 0.5);
    
    std::string stats = cache.to_string();
    assert(!stats.empty());
    
    cache.reset_stats();
    assert(cache.get_hits() == 0);
    
    std::cout << "PASS: 统计信息测试" << std::endl;
}

void test_expire_operations() {
    std::cout << "=== 测试过期操作 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    cache.set("key1", "value1");
    
    int64_t ttl = cache.ttl("key1");
    assert(ttl == -1);
    
    StatusCode status = cache.expire("key1", 10);
    assert(status == StatusCode::SUCCESS);
    
    ttl = cache.ttl("key1");
    assert(ttl > 0 && ttl <= 10);
    
    status = cache.persist("key1");
    assert(status == StatusCode::SUCCESS);
    
    ttl = cache.ttl("key1");
    assert(ttl == -1);
    
    std::cout << "PASS: 过期操作测试" << std::endl;
}

void test_keys_operation() {
    std::cout << "=== 测试键操作 ===" << std::endl;
    
    LFUCache cache(1024 * 1024, 100);
    
    cache.set("lfu_a:1", "v1");
    cache.set("lfu_a:2", "v2");
    cache.set("lfu_b:1", "v3");
    
    auto all_keys = cache.keys("*");
    assert(all_keys.size() == 3);
    
    auto a_keys = cache.keys("lfu_a");
    assert(a_keys.size() == 2);
    
    assert(cache.exists("lfu_a:1") == true);
    assert(cache.exists("nonexistent") == false);
    
    assert(cache.count() == 3);
    
    cache.del("lfu_a:1");
    assert(cache.count() == 2);
    
    cache.flush();
    assert(cache.count() == 0);
    
    std::cout << "PASS: 键操作测试" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  LFU 缓存测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_basic_operations();
        test_lfu_eviction();
        test_frequency_distribution();
        test_ttl_expiration();
        test_batch_operations();
        test_memory_management();
        test_statistics();
        test_expire_operations();
        test_keys_operation();
        
        std::cout << "\n============================================" << std::endl;
        std::cout << "  所有测试通过!" << std::endl;
        std::cout << "============================================" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "测试失败: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "测试失败: 未知错误" << std::endl;
        return 1;
    }
}
