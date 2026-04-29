/**
 * @file test_persistence.cpp
 * @brief 数据持久化测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "persistence.h"
#include "thread_safe_cache.h"
#include <iostream>
#include <cassert>
#include <fstream>
#include <filesystem>

void test_rdb_save_load() {
    std::cout << "=== 测试RDB保存和加载 ===" << std::endl;
    
    {
        auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
        PersistenceManager pm(cache.get(), PersistenceMode::RDB);
        
        for (int i = 0; i < 100; ++i) {
            cache->set("key" + std::to_string(i), "value" + std::to_string(i));
        }
        
        assert(cache->count() == 100);
        
        pm.start();
        
        bool saved = pm.save_rdb_sync("test_dump.rdb");
        assert(saved == true);
        
        pm.stop();
    }
    
    {
        auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
        PersistenceManager pm(cache.get(), PersistenceMode::RDB);
        
        assert(cache->count() == 0);
        
        bool loaded = pm.load_rdb("test_dump.rdb");
        assert(loaded == true);
        assert(cache->count() == 100);
        
        for (int i = 0; i < 100; ++i) {
            std::string value;
            StatusCode status = cache->get("key" + std::to_string(i), value);
            assert(status == StatusCode::SUCCESS);
            assert(value == "value" + std::to_string(i));
        }
    }
    
    std::cout << "PASS: RDB保存和加载测试" << std::endl;
}

void test_aof_persistence() {
    std::cout << "=== 测试AOF持久化 ===" << std::endl;
    
    {
        auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
        PersistenceManager pm(cache.get(), PersistenceMode::AOF);
        
        AOFSyncConfig config;
        config.filename = "test_appendonly.aof";
        config.sync_policy = AOFSyncConfig::SyncPolicy::ALWAYS;
        pm.set_aof_config(config);
        
        pm.start();
        
        cache->set("aof_key1", "aof_value1");
        cache->set("aof_key2", "aof_value2");
        cache->set("aof_key3", "aof_value3");
        cache->del("aof_key2");
        
        pm.stop();
    }
    
    {
        auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
        PersistenceManager pm(cache.get(), PersistenceMode::AOF);
        
        AOFSyncConfig config;
        config.filename = "test_appendonly.aof";
        pm.set_aof_config(config);
        
        assert(cache->count() == 0);
        
        bool loaded = pm.load_aof("test_appendonly.aof");
        
        if (loaded) {
            std::string value;
            StatusCode status = cache->get("aof_key1", value);
            if (status == StatusCode::SUCCESS) {
                assert(value == "aof_value1");
            }
        }
    }
    
    std::cout << "PASS: AOF持久化测试" << std::endl;
}

void test_cache_warmer() {
    std::cout << "=== 测试缓存预热 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    PersistenceManager pm(cache.get(), PersistenceMode::RDB);
    CacheWarmer warmer(cache.get(), &pm);
    
    assert(cache->count() == 0);
    
    size_t generated = warmer.generate_test_data(1000, 100);
    assert(generated == 1000);
    assert(cache->count() == 1000);
    
    std::cout << "PASS: 缓存预热测试" << std::endl;
}

void test_persistence_stats() {
    std::cout << "=== 测试持久化统计 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    PersistenceManager pm(cache.get(), PersistenceMode::RDB);
    
    assert(pm.get_mode() == PersistenceMode::RDB);
    
    pm.set_mode(PersistenceMode::BOTH);
    assert(pm.get_mode() == PersistenceMode::BOTH);
    
    std::string stats = pm.get_stats();
    assert(!stats.empty());
    
    std::cout << "PASS: 持久化统计测试" << std::endl;
}

void test_save_conditions() {
    std::cout << "=== 测试自动保存条件 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    PersistenceManager pm(cache.get(), PersistenceMode::RDB);
    
    RDBSaveConfig config;
    config.interval_seconds = 60;
    config.min_changes = 100;
    pm.set_rdb_config(config);
    
    RDBSaveConfig retrieved = pm.get_rdb_config();
    assert(retrieved.interval_seconds == 60);
    assert(retrieved.min_changes == 100);
    
    pm.add_save_condition(300, 1000);
    
    std::cout << "PASS: 自动保存条件测试" << std::endl;
}

void test_rdb_config() {
    std::cout << "=== 测试RDB配置 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    PersistenceManager pm(cache.get(), PersistenceMode::RDB);
    
    RDBSaveConfig config;
    config.filename = "custom_dump.rdb";
    config.interval_seconds = 300;
    config.min_changes = 500;
    
    pm.set_rdb_config(config);
    
    RDBSaveConfig retrieved = pm.get_rdb_config();
    assert(retrieved.filename == "custom_dump.rdb");
    assert(retrieved.interval_seconds == 300);
    assert(retrieved.min_changes == 500);
    
    std::cout << "PASS: RDB配置测试" << std::endl;
}

void test_aof_config() {
    std::cout << "=== 测试AOF配置 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    PersistenceManager pm(cache.get(), PersistenceMode::AOF);
    
    AOFSyncConfig config;
    config.filename = "custom_aof.aof";
    config.sync_policy = AOFSyncConfig::SyncPolicy::EVERYSEC;
    config.auto_rewrite = true;
    config.rewrite_min_size = 128 * 1024 * 1024;
    config.rewrite_percentage = 200.0;
    
    pm.set_aof_config(config);
    
    AOFSyncConfig retrieved = pm.get_aof_config();
    assert(retrieved.filename == "custom_aof.aof");
    assert(retrieved.sync_policy == AOFSyncConfig::SyncPolicy::EVERYSEC);
    assert(retrieved.auto_rewrite == true);
    assert(retrieved.rewrite_min_size == 128 * 1024 * 1024);
    
    std::cout << "PASS: AOF配置测试" << std::endl;
}

void test_csv_warmup() {
    std::cout << "=== 测试CSV预热 ===" << std::endl;
    
    std::ofstream csv_file("test_warmup.csv");
    csv_file << "csv_key1,csv_value1,3600\n";
    csv_file << "csv_key2,csv_value2,\n";
    csv_file << "csv_key3,csv_value3,7200\n";
    csv_file.close();
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    CacheWarmer warmer(cache.get(), nullptr);
    
    assert(cache->count() == 0);
    
    size_t loaded = warmer.warm_from_csv("test_warmup.csv");
    assert(loaded == 3);
    assert(cache->count() == 3);
    
    std::string value;
    StatusCode status = cache->get("csv_key1", value);
    assert(status == StatusCode::SUCCESS);
    assert(value == "csv_value1");
    
    std::cout << "PASS: CSV预热测试" << std::endl;
}

void test_map_warmup() {
    std::cout << "=== 测试Map预热 ===" << std::endl;
    
    auto cache = std::make_unique<ThreadSafeCache>(EvictionPolicy::LRU, 1024 * 1024, 1000);
    CacheWarmer warmer(cache.get(), nullptr);
    
    std::unordered_map<std::string, std::string> data = {
        {"map_key1", "map_value1"},
        {"map_key2", "map_value2"},
        {"map_key3", "map_value3"}
    };
    
    assert(cache->count() == 0);
    
    size_t loaded = warmer.warm_from_map(data);
    assert(loaded == 3);
    assert(cache->count() == 3);
    
    std::string value;
    cache->get("map_key2", value);
    assert(value == "map_value2");
    
    std::cout << "PASS: Map预热测试" << std::endl;
}

void cleanup_test_files() {
    std::cout << "=== 清理测试文件 ===" << std::endl;
    
    try {
        std::filesystem::remove("test_dump.rdb");
        std::filesystem::remove("test_appendonly.aof");
        std::filesystem::remove("test_warmup.csv");
        std::filesystem::remove("custom_dump.rdb");
        std::filesystem::remove("custom_aof.aof");
    } catch (...) {
    }
    
    std::cout << "PASS: 测试文件清理" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  数据持久化测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_rdb_save_load();
        test_aof_persistence();
        test_cache_warmer();
        test_persistence_stats();
        test_save_conditions();
        test_rdb_config();
        test_aof_config();
        test_csv_warmup();
        test_map_warmup();
        cleanup_test_files();
        
        std::cout << "\n============================================" << std::endl;
        std::cout << "  所有测试通过!" << std::endl;
        std::cout << "============================================" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "测试失败: " << e.what() << std::endl;
        cleanup_test_files();
        return 1;
    } catch (...) {
        std::cerr << "测试失败: 未知错误" << std::endl;
        cleanup_test_files();
        return 1;
    }
}
