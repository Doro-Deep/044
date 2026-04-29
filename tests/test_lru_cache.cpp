/**
 * @file test_lru_cache.cpp
 * @brief LRU缓存测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "lru_cache.h"
#include <iostream>
#include <cassert>
#include <thread>

void test_basic_operations() {
    std::cout << "=== 测试基本操作 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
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

void test_eviction_policy() {
    std::cout << "=== 测试淘汰策略 ===" << std::endl;
    
    LRUCache cache(100, 3);
    
    cache.set("key1", "1");
    cache.set("key2", "2");
    cache.set("key3", "3");
    assert(cache.count() == 3);
    
    cache.set("key4", "4");
    assert(cache.count() == 3);
    
    std::string value;
    StatusCode status = cache.get("key1", value);
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    status = cache.get("key2", value);
    assert(status == StatusCode::SUCCESS);
    
    cache.set("key5", "5");
    
    status = cache.get("key3", value);
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    status = cache.get("key2", value);
    assert(status == StatusCode::SUCCESS);
    
    std::cout << "PASS: 淘汰策略测试" << std::endl;
}

void test_ttl_expiration() {
    std::cout << "=== 测试过期时间 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    cache.set("key1", "value1", 1);
    cache.set("key2", "value2", 0);
    
    std::string value;
    StatusCode status = cache.get("key1", value);
    assert(status == StatusCode::SUCCESS);
    assert(value == "value1");
    
    int64_t ttl = cache.ttl("key1");
    assert(ttl > 0);
    
    ttl = cache.ttl("key2");
    assert(ttl == -1);
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    status = cache.get("key1", value);
    assert(status == StatusCode::EXPIRED);
    
    status = cache.get("key2", value);
    assert(status == StatusCode::SUCCESS);
    
    size_t cleaned = cache.cleanup_expired();
    assert(cleaned >= 1);
    
    std::cout << "PASS: 过期时间测试" << std::endl;
}

void test_batch_operations() {
    std::cout << "=== 测试批量操作 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    std::unordered_map<std::string, std::string> kv = {
        {"batch1", "value1"},
        {"batch2", "value2"},
        {"batch3", "value3"}
    };
    
    size_t set_count = cache.mset(kv);
    assert(set_count == 3);
    assert(cache.count() == 3);
    
    std::vector<std::string> keys = {"batch1", "batch2", "nonexistent", "batch3"};
    std::unordered_map<std::string, std::string> values;
    
    size_t get_count = cache.mget(keys, values);
    assert(get_count == 3);
    assert(values["batch1"] == "value1");
    assert(values["batch2"] == "value2");
    assert(values["batch3"] == "value3");
    assert(values.find("nonexistent") == values.end());
    
    std::cout << "PASS: 批量操作测试" << std::endl;
}

void test_delete_operations() {
    std::cout << "=== 测试删除操作 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    cache.set("del1", "value1");
    cache.set("del2", "value2");
    assert(cache.count() == 2);
    
    StatusCode status = cache.del("del1");
    assert(status == StatusCode::SUCCESS);
    assert(cache.count() == 1);
    
    status = cache.del("nonexistent");
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    assert(cache.exists("del2") == true);
    assert(cache.exists("del1") == false);
    
    std::cout << "PASS: 删除操作测试" << std::endl;
}

void test_flush_operation() {
    std::cout << "=== 测试清空操作 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    for (int i = 0; i < 10; ++i) {
        cache.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    assert(cache.count() == 10);
    
    cache.flush();
    assert(cache.count() == 0);
    
    std::string value;
    assert(cache.get("key0", value) == StatusCode::KEY_NOT_FOUND);
    
    std::cout << "PASS: 清空操作测试" << std::endl;
}

void test_expire_operations() {
    std::cout << "=== 测试过期操作 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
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
    
    status = cache.expire("nonexistent", 10);
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    std::cout << "PASS: 过期操作测试" << std::endl;
}

void test_memory_limits() {
    std::cout << "=== 测试内存限制 ===" << std::endl;
    
    LRUCache cache(100, 1000);
    
    assert(cache.get_max_memory() == 100);
    assert(cache.get_used_memory() == 0);
    
    std::string value(50, 'x');
    cache.set("key1", value);
    
    size_t used = cache.get_used_memory();
    assert(used > 0);
    
    cache.set_max_memory(50);
    
    std::cout << "PASS: 内存限制测试" << std::endl;
}

void test_keys_pattern() {
    std::cout << "=== 测试键模式匹配 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    cache.set("user:1", "Alice");
    cache.set("user:2", "Bob");
    cache.set("product:1", "Book");
    cache.set("product:2", "Pen");
    
    auto all_keys = cache.keys("*");
    assert(all_keys.size() == 4);
    
    auto user_keys = cache.keys("user");
    assert(user_keys.size() == 2);
    
    std::cout << "PASS: 键模式匹配测试" << std::endl;
}

void test_statistics() {
    std::cout << "=== 测试统计信息 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    assert(cache.get_hits() == 0);
    assert(cache.get_misses() == 0);
    assert(cache.get_evicted_count() == 0);
    assert(cache.get_expired_count() == 0);
    
    cache.set("key1", "value1");
    
    std::string value;
    cache.get("key1", value);
    cache.get("key2", value);
    
    assert(cache.get_hits() == 1);
    assert(cache.get_misses() == 1);
    assert(cache.get_hit_rate() == 0.5);
    
    std::string stats = cache.to_string();
    assert(!stats.empty());
    
    cache.reset_stats();
    assert(cache.get_hits() == 0);
    
    std::cout << "PASS: 统计信息测试" << std::endl;
}

void test_edge_cases() {
    std::cout << "=== 测试边界情况 ===" << std::endl;
    
    LRUCache cache(1024 * 1024, 100);
    
    std::string empty_value;
    StatusCode status = cache.set("empty", "");
    assert(status == StatusCode::SUCCESS);
    
    std::string value;
    status = cache.get("empty", value);
    assert(status == StatusCode::SUCCESS);
    assert(value.empty());
    
    std::string long_key(MAX_KEY_LENGTH, 'a');
    status = cache.set(long_key, "value");
    assert(status == StatusCode::SUCCESS);
    
    std::string too_long_key(MAX_KEY_LENGTH + 1, 'a');
    status = cache.set(too_long_key, "value");
    assert(status == StatusCode::INVALID_ARGUMENT);
    
    status = cache.set("", "value");
    assert(status == StatusCode::INVALID_ARGUMENT);
    
    std::cout << "PASS: 边界情况测试" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  LRU 缓存测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_basic_operations();
        test_eviction_policy();
        test_ttl_expiration();
        test_batch_operations();
        test_delete_operations();
        test_flush_operation();
        test_expire_operations();
        test_memory_limits();
        test_keys_pattern();
        test_statistics();
        test_edge_cases();
        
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
