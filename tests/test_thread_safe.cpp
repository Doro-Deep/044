/**
 * @file test_thread_safe.cpp
 * @brief 线程安全缓存测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "thread_safe_cache.h"
#include <iostream>
#include <cassert>
#include <vector>
#include <atomic>
#include <chrono>

void test_basic_thread_safe() {
    std::cout << "=== 测试基本线程安全 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 1000);
    
    cache.set("key1", "value1");
    
    std::string value;
    StatusCode status = cache.get("key1", value);
    assert(status == StatusCode::SUCCESS);
    assert(value == "value1");
    
    std::cout << "PASS: 基本线程安全测试" << std::endl;
}

void test_concurrent_reads() {
    std::cout << "=== 测试并发读取 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 1000);
    
    for (int i = 0; i < 100; ++i) {
        cache.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    const int num_threads = 10;
    const int reads_per_thread = 1000;
    std::atomic<size_t> total_reads(0);
    std::atomic<size_t> errors(0);
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, &total_reads, &errors, reads_per_thread]() {
            for (int i = 0; i < reads_per_thread; ++i) {
                int key_idx = i % 100;
                std::string key = "key" + std::to_string(key_idx);
                std::string expected = "value" + std::to_string(key_idx);
                
                std::string value;
                StatusCode status = cache.get(key, value);
                
                if (status == StatusCode::SUCCESS) {
                    if (value == expected) {
                        total_reads++;
                    } else {
                        errors++;
                    }
                } else {
                    errors++;
                }
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    assert(errors == 0);
    assert(total_reads == static_cast<size_t>(num_threads * reads_per_thread));
    
    std::cout << "PASS: 并发读取测试" << std::endl;
}

void test_concurrent_writes() {
    std::cout << "=== 测试并发写入 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 10000);
    
    const int num_threads = 10;
    const int writes_per_thread = 1000;
    std::atomic<size_t> total_writes(0);
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([t, &cache, &total_writes, writes_per_thread]() {
            for (int i = 0; i < writes_per_thread; ++i) {
                std::string key = "thread" + std::to_string(t) + "_key" + std::to_string(i);
                std::string value = "value" + std::to_string(i);
                
                StatusCode status = cache.set(key, value);
                if (status == StatusCode::SUCCESS) {
                    total_writes++;
                }
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    assert(total_writes == static_cast<size_t>(num_threads * writes_per_thread));
    
    for (int t = 0; t < num_threads; ++t) {
        for (int i = 0; i < 100; ++i) {
            std::string key = "thread" + std::to_string(t) + "_key" + std::to_string(i);
            std::string expected = "value" + std::to_string(i);
            
            std::string value;
            StatusCode status = cache.get(key, value);
            assert(status == StatusCode::SUCCESS);
            assert(value == expected);
        }
    }
    
    std::cout << "PASS: 并发写入测试" << std::endl;
}

void test_concurrent_mixed() {
    std::cout << "=== 测试混合并发操作 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 1000);
    
    for (int i = 0; i < 100; ++i) {
        cache.set("init_key" + std::to_string(i), "init_value" + std::to_string(i));
    }
    
    const int num_threads = 20;
    const int operations_per_thread = 500;
    std::atomic<size_t> total_operations(0);
    std::atomic<size_t> read_success(0);
    std::atomic<size_t> write_success(0);
    std::atomic<size_t> delete_success(0);
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([t, &cache, &total_operations, &read_success, &write_success, &delete_success, operations_per_thread]() {
            for (int i = 0; i < operations_per_thread; ++i) {
                int op_type = i % 3;
                int key_idx = (t * operations_per_thread + i) % 200;
                
                if (op_type == 0) {
                    std::string key = "init_key" + std::to_string(key_idx % 100);
                    std::string value;
                    StatusCode status = cache.get(key, value);
                    if (status == StatusCode::SUCCESS) {
                        read_success++;
                    }
                    total_operations++;
                } else if (op_type == 1) {
                    std::string key = "write_key" + std::to_string(key_idx);
                    std::string value = "value" + std::to_string(i);
                    StatusCode status = cache.set(key, value);
                    if (status == StatusCode::SUCCESS) {
                        write_success++;
                    }
                    total_operations++;
                } else {
                    std::string key = "write_key" + std::to_string(key_idx);
                    StatusCode status = cache.del(key);
                    if (status == StatusCode::SUCCESS || status == StatusCode::KEY_NOT_FOUND) {
                        delete_success++;
                    }
                    total_operations++;
                }
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    assert(total_operations == static_cast<size_t>(num_threads * operations_per_thread));
    
    std::cout << "PASS: 混合并发操作测试" << std::endl;
}

void test_concurrent_stats() {
    std::cout << "=== 测试并发统计 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 1000);
    
    for (int i = 0; i < 50; ++i) {
        cache.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    const int num_threads = 10;
    const int operations_per_thread = 100;
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&cache, operations_per_thread]() {
            for (int i = 0; i < operations_per_thread; ++i) {
                size_t count = cache.count();
                size_t memory = cache.get_used_memory();
                size_t max_mem = cache.get_max_memory();
                
                assert(count <= 100);
                assert(memory <= max_mem);
                
                auto keys = cache.keys("*");
                assert(keys.size() == count);
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "PASS: 并发统计测试" << std::endl;
}

void test_cleanup_thread() {
    std::cout << "=== 测试后台清理线程 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 1024 * 1024, 1000, true, 100);
    
    cache.set("expire_key", "value", 1);
    
    std::string value;
    StatusCode status = cache.get("expire_key", value);
    assert(status == StatusCode::SUCCESS);
    
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    
    status = cache.get("expire_key", value);
    assert(status == StatusCode::EXPIRED || status == StatusCode::KEY_NOT_FOUND);
    
    std::cout << "PASS: 后台清理线程测试" << std::endl;
}

void test_sharded_cache() {
    std::cout << "=== 测试分段缓存 ===" << std::endl;
    
    ShardedCache cache(4, EvictionPolicy::LRU, 256 * 1024, 250);
    
    for (int i = 0; i < 100; ++i) {
        cache.set("shard_key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    assert(cache.count() == 100);
    assert(cache.get_shard_count() == 4);
    
    for (int i = 0; i < 100; ++i) {
        std::string value;
        StatusCode status = cache.get("shard_key" + std::to_string(i), value);
        assert(status == StatusCode::SUCCESS);
        assert(value == "value" + std::to_string(i));
    }
    
    for (size_t i = 0; i < cache.get_shard_count(); ++i) {
        std::string stats = cache.get_shard_stats(i);
        assert(!stats.empty());
    }
    
    std::cout << "PASS: 分段缓存测试" << std::endl;
}

void test_concurrent_sharded() {
    std::cout << "=== 测试分段缓存并发 ===" << std::endl;
    
    ShardedCache cache(8, EvictionPolicy::LRU, 128 * 1024, 125);
    
    const int num_threads = 20;
    const int operations_per_thread = 200;
    
    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([t, &cache, operations_per_thread]() {
            for (int i = 0; i < operations_per_thread; ++i) {
                std::string key = "shard_thread" + std::to_string(t) + "_key" + std::to_string(i);
                std::string value = "value" + std::to_string(i);
                
                cache.set(key, value);
                
                std::string read_value;
                cache.get(key, read_value);
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    double hit_rate = cache.get_hit_rate();
    std::cout << "Hit rate: " << (hit_rate * 100) << "%" << std::endl;
    
    std::cout << "PASS: 分段缓存并发测试" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  线程安全缓存测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_basic_thread_safe();
        test_concurrent_reads();
        test_concurrent_writes();
        test_concurrent_mixed();
        test_concurrent_stats();
        test_cleanup_thread();
        test_sharded_cache();
        test_concurrent_sharded();
        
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
