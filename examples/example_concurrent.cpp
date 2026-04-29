/**
 * @file example_concurrent.cpp
 * @brief 分布式缓存系统并发使用示例
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本示例展示了分布式缓存系统的并发使用：
 * - 多线程并发读写
 * - 分段缓存性能对比
 * - 并发统计
 */

#include "thread_safe_cache.h"
#include "lru_cache.h"
#include "lfu_cache.h"
#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <iomanip>

void print_separator() {
    std::cout << "========================================" << std::endl;
}

class ConcurrentTester {
private:
    size_t num_threads_;
    size_t operations_per_thread_;
    size_t num_keys_;
    
public:
    ConcurrentTester(size_t num_threads, size_t operations_per_thread, size_t num_keys)
        : num_threads_(num_threads),
          operations_per_thread_(operations_per_thread),
          num_keys_(num_keys) {}
    
    template<typename CacheType>
    double test_read_performance(CacheType& cache, const std::string& name) {
        std::cout << "\n--- " << name << " 读取性能测试 ---" << std::endl;
        
        for (size_t i = 0; i < num_keys_; ++i) {
            cache.set("key" + std::to_string(i), "value" + std::to_string(i));
        }
        
        std::atomic<size_t> total_reads(0);
        std::atomic<size_t> errors(0);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (size_t t = 0; t < num_threads_; ++t) {
            threads.emplace_back([this, &cache, &total_reads, &errors, t]() {
                for (size_t i = 0; i < operations_per_thread_; ++i) {
                    size_t key_idx = (t * operations_per_thread_ + i) % num_keys_;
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
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        double total_ops = num_threads_ * operations_per_thread_;
        double ops_per_sec = (total_ops / duration.count()) * 1000000.0;
        
        std::cout << "Threads: " << num_threads_ << std::endl;
        std::cout << "Operations per thread: " << operations_per_thread_ << std::endl;
        std::cout << "Total operations: " << static_cast<size_t>(total_ops) << std::endl;
        std::cout << "Successful reads: " << total_reads << std::endl;
        std::cout << "Errors: " << errors << std::endl;
        std::cout << "Duration: " << duration.count() / 1000.0 << " ms" << std::endl;
        std::cout << "Throughput: " << std::fixed << std::setprecision(0) 
                  << ops_per_sec << " ops/sec" << std::endl;
        
        return ops_per_sec;
    }
    
    template<typename CacheType>
    double test_write_performance(CacheType& cache, const std::string& name) {
        std::cout << "\n--- " << name << " 写入性能测试 ---" << std::endl;
        
        std::atomic<size_t> total_writes(0);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (size_t t = 0; t < num_threads_; ++t) {
            threads.emplace_back([this, &cache, &total_writes, t]() {
                for (size_t i = 0; i < operations_per_thread_; ++i) {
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
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        double total_ops = num_threads_ * operations_per_thread_;
        double ops_per_sec = (total_ops / duration.count()) * 1000000.0;
        
        std::cout << "Threads: " << num_threads_ << std::endl;
        std::cout << "Operations per thread: " << operations_per_thread_ << std::endl;
        std::cout << "Total operations: " << static_cast<size_t>(total_ops) << std::endl;
        std::cout << "Successful writes: " << total_writes << std::endl;
        std::cout << "Duration: " << duration.count() / 1000.0 << " ms" << std::endl;
        std::cout << "Throughput: " << std::fixed << std::setprecision(0) 
                  << ops_per_sec << " ops/sec" << std::endl;
        
        return ops_per_sec;
    }
    
    template<typename CacheType>
    double test_mixed_performance(CacheType& cache, const std::string& name) {
        std::cout << "\n--- " << name << " 混合读写性能测试 ---" << std::endl;
        
        for (size_t i = 0; i < num_keys_; ++i) {
            cache.set("init_key" + std::to_string(i), "value" + std::to_string(i));
        }
        
        std::atomic<size_t> total_reads(0);
        std::atomic<size_t> total_writes(0);
        std::atomic<size_t> total_deletes(0);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        for (size_t t = 0; t < num_threads_; ++t) {
            threads.emplace_back([this, &cache, &total_reads, &total_writes, &total_deletes, t]() {
                for (size_t i = 0; i < operations_per_thread_; ++i) {
                    int op_type = (t * operations_per_thread_ + i) % 3;
                    size_t key_idx = (t * operations_per_thread_ + i) % num_keys_;
                    
                    if (op_type == 0) {
                        std::string key = "init_key" + std::to_string(key_idx);
                        std::string value;
                        if (cache.get(key, value) == StatusCode::SUCCESS) {
                            total_reads++;
                        }
                    } else if (op_type == 1) {
                        std::string key = "write_key" + std::to_string(key_idx);
                        std::string value = "value" + std::to_string(i);
                        if (cache.set(key, value) == StatusCode::SUCCESS) {
                            total_writes++;
                        }
                    } else {
                        std::string key = "write_key" + std::to_string(key_idx);
                        if (cache.del(key) == StatusCode::SUCCESS) {
                            total_deletes++;
                        }
                    }
                }
            });
        }
        
        for (auto& thread : threads) {
            thread.join();
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        double total_ops = num_threads_ * operations_per_thread_;
        double ops_per_sec = (total_ops / duration.count()) * 1000000.0;
        
        std::cout << "Threads: " << num_threads_ << std::endl;
        std::cout << "Operations per thread: " << operations_per_thread_ << std::endl;
        std::cout << "Total operations: " << static_cast<size_t>(total_ops) << std::endl;
        std::cout << "Successful reads: " << total_reads << std::endl;
        std::cout << "Successful writes: " << total_writes << std::endl;
        std::cout << "Successful deletes: " << total_deletes << std::endl;
        std::cout << "Duration: " << duration.count() / 1000.0 << " ms" << std::endl;
        std::cout << "Throughput: " << std::fixed << std::setprecision(0) 
                  << ops_per_sec << " ops/sec" << std::endl;
        
        return ops_per_sec;
    }
};

void example_thread_safe_cache() {
    std::cout << "\n=== 示例1: 线程安全缓存 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000);
    
    cache.set("shared_key", "shared_value");
    
    std::atomic<bool> error(false);
    
    std::vector<std::thread> threads;
    for (int t = 0; t < 10; ++t) {
        threads.emplace_back([&cache, &error, t]() {
            for (int i = 0; i < 1000; ++i) {
                std::string key = "thread" + std::to_string(t) + "_key" + std::to_string(i);
                std::string value = "value" + std::to_string(i);
                
                cache.set(key, value);
                
                std::string read_value;
                StatusCode status = cache.get(key, read_value);
                
                if (status != StatusCode::SUCCESS || read_value != value) {
                    error = true;
                }
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "Concurrent test " << (error ? "FAILED" : "PASSED") << std::endl;
    std::cout << "Total entries: " << cache.count() << std::endl;
}

void example_sharded_cache() {
    std::cout << "\n=== 示例2: 分段缓存 ===" << std::endl;
    
    ShardedCache cache(8, EvictionPolicy::LRU, 128 * 1024, 125);
    
    std::cout << "Shard count: " << cache.get_shard_count() << std::endl;
    
    for (size_t i = 0; i < cache.get_shard_count(); ++i) {
        std::cout << "\nShard " << i << " stats:" << std::endl;
        std::cout << cache.get_shard_stats(i) << std::endl;
    }
    
    for (int i = 0; i < 100; ++i) {
        cache.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    std::cout << "\nTotal entries after insertion: " << cache.count() << std::endl;
    std::cout << "Used memory: " << cache.get_used_memory() << " bytes" << std::endl;
    std::cout << "Hit rate: " << std::fixed << std::setprecision(2) 
              << (cache.get_hit_rate() * 100) << "%" << std::endl;
    
    for (int i = 0; i < 100; ++i) {
        std::string value;
        cache.get("key" + std::to_string(i), value);
    }
    
    std::cout << "\nAfter reads - Hit rate: " << std::fixed << std::setprecision(2) 
              << (cache.get_hit_rate() * 100) << "%" << std::endl;
}

void example_performance_comparison() {
    std::cout << "\n=== 示例3: 性能对比测试 ===" << std::endl;
    
    const size_t num_threads = 10;
    const size_t operations_per_thread = 5000;
    const size_t num_keys = 1000;
    
    ConcurrentTester tester(num_threads, operations_per_thread, num_keys);
    
    std::cout << "\n测试配置:" << std::endl;
    std::cout << "  线程数: " << num_threads << std::endl;
    std::cout << "  每线程操作数: " << operations_per_thread << std::endl;
    std::cout << "  键数量: " << num_keys << std::endl;
    
    std::cout << "\n========== ThreadSafeCache (单锁) ==========" << std::endl;
    {
        ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000, false);
        double read_throughput = tester.test_read_performance(cache, "ThreadSafeCache");
    }
    
    {
        ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000, false);
        double write_throughput = tester.test_write_performance(cache, "ThreadSafeCache");
    }
    
    {
        ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000, false);
        double mixed_throughput = tester.test_mixed_performance(cache, "ThreadSafeCache");
    }
    
    std::cout << "\n========== ShardedCache (分段锁) ==========" << std::endl;
    {
        ShardedCache cache(16, EvictionPolicy::LRU, 64 * 1024, 625);
        double read_throughput = tester.test_read_performance(cache, "ShardedCache (16 shards)");
    }
    
    {
        ShardedCache cache(16, EvictionPolicy::LRU, 64 * 1024, 625);
        double write_throughput = tester.test_write_performance(cache, "ShardedCache (16 shards)");
    }
    
    {
        ShardedCache cache(16, EvictionPolicy::LRU, 64 * 1024, 625);
        double mixed_throughput = tester.test_mixed_performance(cache, "ShardedCache (16 shards)");
    }
}

void example_cleanup_thread() {
    std::cout << "\n=== 示例4: 后台清理线程 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000, true, 100);
    
    std::cout << "设置带过期时间的键 (TTL=1秒)..." << std::endl;
    
    for (int i = 0; i < 100; ++i) {
        if (cache.get_cache()) {
            cache.get_cache()->set("expire_key" + std::to_string(i), "value" + std::to_string(i));
        }
    }
    
    std::cout << "初始键数量: " << cache.count() << std::endl;
    
    std::cout << "等待后台清理线程执行..." << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    
    std::cout << "清理后键数量: " << cache.count() << std::endl;
    
    cache.stop_cleanup_thread();
    std::cout << "清理线程已停止" << std::endl;
}

void example_concurrent_stats() {
    std::cout << "\n=== 示例5: 并发统计 ===" << std::endl;
    
    ThreadSafeCache cache(EvictionPolicy::LRU, 100 * 1024 * 1024, 10000);
    
    for (int i = 0; i < 100; ++i) {
        cache.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    std::vector<std::thread> threads;
    for (int t = 0; t < 10; ++t) {
        threads.emplace_back([&cache]() {
            for (int i = 0; i < 100; ++i) {
                size_t count = cache.count();
                size_t memory = cache.get_used_memory();
                size_t max_mem = cache.get_max_memory();
                
                auto keys = cache.keys("key*");
                
                std::string value;
                cache.get("key" + std::to_string(i % 100), value);
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "并发统计测试完成" << std::endl;
    std::cout << "\n最终统计:" << std::endl;
    std::cout << "  键数量: " << cache.count() << std::endl;
    std::cout << "  已用内存: " << cache.get_used_memory() << " bytes" << std::endl;
    std::cout << "  最大内存: " << cache.get_max_memory() << " bytes" << std::endl;
    std::cout << "  命中率: " << std::fixed << std::setprecision(2) 
              << (cache.get_hit_rate() * 100) << "%" << std::endl;
    std::cout << "  总并发读: " << cache.get_total_concurrent_reads() << std::endl;
    std::cout << "  总并发写: " << cache.get_total_concurrent_writes() << std::endl;
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "  分布式缓存系统 - 并发使用示例" << std::endl;
    std::cout << "========================================" << std::endl;
    
    try {
        example_thread_safe_cache();
        example_sharded_cache();
        example_cleanup_thread();
        example_concurrent_stats();
        example_performance_comparison();
        
        std::cout << "\n========================================" << std::endl;
        std::cout << "  所有示例执行完成!" << std::endl;
        std::cout << "========================================" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "示例执行失败: " << e.what() << std::endl;
        return 1;
    }
}
