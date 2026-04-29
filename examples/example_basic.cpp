/**
 * @file example_basic.cpp
 * @brief 分布式缓存系统基本使用示例
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本示例展示了分布式缓存系统的基本使用方法：
 * - 缓存基本操作 (SET, GET, DEL, EXISTS)
 * - 缓存过期设置
 * - 批量操作
 * - 统计信息获取
 */

#include "cache_server.h"
#include <iostream>
#include <iomanip>

void print_separator() {
    std::cout << "========================================" << std::endl;
}

void example_basic_operations() {
    std::cout << "\n=== 示例1: 基本缓存操作 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    StatusCode status = server.set("user:1", "Alice");
    std::cout << "SET user:1 Alice -> " << status_to_string(status) << std::endl;
    
    status = server.set("user:2", "Bob");
    std::cout << "SET user:2 Bob -> " << status_to_string(status) << std::endl;
    
    status = server.set("user:3", "Charlie");
    std::cout << "SET user:3 Charlie -> " << status_to_string(status) << std::endl;
    
    std::string value;
    status = server.get("user:1", value);
    std::cout << "GET user:1 -> " << status_to_string(status) << ", value=" << value << std::endl;
    
    bool exists = server.exists("user:2");
    std::cout << "EXISTS user:2 -> " << (exists ? "true" : "false") << std::endl;
    
    exists = server.exists("nonexistent");
    std::cout << "EXISTS nonexistent -> " << (exists ? "true" : "false") << std::endl;
    
    status = server.del("user:3");
    std::cout << "DEL user:3 -> " << status_to_string(status) << std::endl;
    
    status = server.get("user:3", value);
    std::cout << "GET user:3 after delete -> " << status_to_string(status) << std::endl;
}

void example_ttl_operations() {
    std::cout << "\n=== 示例2: 缓存过期操作 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    server.set("session:1001", "active");
    
    std::string value;
    
    int64_t ttl = -1;
    if (server.get_cache()) {
        ttl = server.get_cache()->ttl("session:1001");
    }
    std::cout << "TTL session:1001 (no expiry) -> " << ttl << std::endl;
    
    server.set("session:1002", "active");
    
    if (server.get_cache()) {
        server.get_cache()->expire("session:1002", 3600);
    }
    
    if (server.get_cache()) {
        ttl = server.get_cache()->ttl("session:1002");
    }
    std::cout << "TTL session:1002 (set to 3600s) -> " << ttl << std::endl;
    
    if (server.get_cache()) {
        server.get_cache()->persist("session:1002");
    }
    
    if (server.get_cache()) {
        ttl = server.get_cache()->ttl("session:1002");
    }
    std::cout << "TTL session:1002 (after persist) -> " << ttl << std::endl;
}

void example_batch_operations() {
    std::cout << "\n=== 示例3: 批量操作 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    ProtocolResponse response;
    
    response = server.execute_command("MSET", {
        "product:1", "Laptop",
        "product:2", "Phone",
        "product:3", "Tablet",
        "product:4", "Watch"
    });
    std::cout << "MSET 4 products -> " << response.simple_string << std::endl;
    
    response = server.execute_command("MGET", {
        "product:1", "product:2", "product:5", "product:4"
    });
    
    std::cout << "MGET 4 keys ->" << std::endl;
    for (size_t i = 0; i < response.array_items.size(); ++i) {
        const auto& item = response.array_items[i];
        if (item.is_null) {
            std::cout << "  [" << i << "] (nil)" << std::endl;
        } else {
            std::cout << "  [" << i << "] " << item.bulk_string << std::endl;
        }
    }
    
    std::vector<std::string> keys = server.keys("product:*");
    std::cout << "KEYS product:* -> " << keys.size() << " keys found" << std::endl;
    for (const auto& key : keys) {
        std::cout << "  - " << key << std::endl;
    }
}

void example_statistics() {
    std::cout << "\n=== 示例4: 统计信息 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    for (int i = 0; i < 100; ++i) {
        server.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    std::string value;
    for (int i = 0; i < 150; ++i) {
        if (i < 100) {
            server.get("key" + std::to_string(i), value);
        } else {
            server.get("nonexistent" + std::to_string(i), value);
        }
    }
    
    std::cout << "--- 缓存统计 ---" << std::endl;
    if (server.get_cache()) {
        std::cout << "Total entries: " << server.get_cache()->count() << std::endl;
        std::cout << "Memory used: " << server.get_cache()->get_used_memory() << " bytes" << std::endl;
        std::cout << "Hits: " << server.get_cache()->get_hits() << std::endl;
        std::cout << "Misses: " << server.get_cache()->get_misses() << std::endl;
        std::cout << "Hit rate: " << std::fixed << std::setprecision(2) 
                  << (server.get_cache()->get_hit_rate() * 100) << "%" << std::endl;
    }
    
    ProtocolResponse info = server.execute_command("INFO", {"stats"});
    std::cout << "\n--- INFO stats ---" << std::endl;
    std::cout << info.bulk_string.substr(0, std::min(info.bulk_string.size(), size_t(500)));
    if (info.bulk_string.size() > 500) {
        std::cout << "... (truncated)";
    }
    std::cout << std::endl;
}

void example_command_execution() {
    std::cout << "\n=== 示例5: 命令执行 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    ProtocolResponse response;
    
    response = server.execute_command("PING", {});
    std::cout << "PING -> " << response.simple_string << std::endl;
    
    response = server.execute_command("ECHO", {"Hello, Distributed Cache!"});
    std::cout << "ECHO \"Hello...\" -> " << response.bulk_string << std::endl;
    
    response = server.execute_command("SET", {"mykey", "myvalue"});
    std::cout << "SET mykey myvalue -> " << response.simple_string << std::endl;
    
    response = server.execute_command("GET", {"mykey"});
    std::cout << "GET mykey -> " << response.bulk_string << std::endl;
    
    response = server.execute_command("EXISTS", {"mykey"});
    std::cout << "EXISTS mykey -> " << response.integer_value << std::endl;
    
    response = server.execute_command("EXISTS", {"notexist"});
    std::cout << "EXISTS notexist -> " << response.integer_value << std::endl;
    
    response = server.execute_command("DBSIZE", {});
    std::cout << "DBSIZE -> " << response.integer_value << std::endl;
    
    response = server.execute_command("DEL", {"mykey"});
    std::cout << "DEL mykey -> " << response.integer_value << std::endl;
    
    response = server.execute_command("EXISTS", {"mykey"});
    std::cout << "EXISTS mykey after DEL -> " << response.integer_value << std::endl;
    
    response = server.execute_command("FLUSHDB", {});
    std::cout << "FLUSHDB -> " << response.simple_string << std::endl;
}

void example_test_data() {
    std::cout << "\n=== 示例6: 测试数据生成 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    size_t count = 1000;
    std::cout << "Generating " << count << " test entries..." << std::endl;
    
    size_t generated = server.generate_test_data(count, 100);
    std::cout << "Generated " << generated << " entries" << std::endl;
    
    auto keys = server.keys("test_key_*");
    std::cout << "Total keys: " << keys.size() << std::endl;
    
    std::string value;
    for (size_t i = 0; i < 5; ++i) {
        server.get("test_key_" + std::to_string(i), value);
        std::cout << "  test_key_" << i << " = " << value.substr(0, 30) << "..." << std::endl;
    }
}

void example_raw_command() {
    std::cout << "\n=== 示例7: 原始命令执行 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    std::string response;
    
    response = server.execute_raw_command("SET rawkey1 rawvalue1");
    std::cout << "RAW: SET rawkey1 rawvalue1" << std::endl;
    std::cout << "Response: " << response;
    
    response = server.execute_raw_command("GET rawkey1");
    std::cout << "RAW: GET rawkey1" << std::endl;
    std::cout << "Response: " << response;
    
    response = server.execute_raw_command("PING");
    std::cout << "RAW: PING" << std::endl;
    std::cout << "Response: " << response;
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "  分布式缓存系统 - 基本使用示例" << std::endl;
    std::cout << "========================================" << std::endl;
    
    try {
        example_basic_operations();
        example_ttl_operations();
        example_batch_operations();
        example_statistics();
        example_command_execution();
        example_test_data();
        example_raw_command();
        
        std::cout << "\n========================================" << std::endl;
        std::cout << "  所有示例执行完成!" << std::endl;
        std::cout << "========================================" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "示例执行失败: " << e.what() << std::endl;
        return 1;
    }
}
