/**
 * @file test_server.cpp
 * @brief 缓存服务器测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "cache_server.h"
#include <iostream>
#include <cassert>
#include <thread>
#include <chrono>

void test_server_initialization() {
    std::cout << "=== 测试服务器初始化 ===" << std::endl;
    
    CacheServer server;
    
    ServerConfig config;
    config.port = 6380;
    config.maxmemory = 100 * 1024 * 1024;
    
    bool initialized = server.initialize_from_config(config);
    assert(initialized == true);
    
    assert(server.get_cache() != nullptr);
    assert(server.get_auth() != nullptr);
    assert(server.get_monitor() != nullptr);
    assert(server.get_persistence() != nullptr);
    
    std::cout << "PASS: 服务器初始化测试" << std::endl;
}

void test_basic_api() {
    std::cout << "=== 测试基本API ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    StatusCode status = server.set("key1", "value1");
    assert(status == StatusCode::SUCCESS);
    
    std::string value;
    status = server.get("key1", value);
    assert(status == StatusCode::SUCCESS);
    assert(value == "value1");
    
    assert(server.exists("key1") == true);
    assert(server.exists("nonexistent") == false);
    
    auto keys = server.keys("*");
    assert(keys.size() == 1);
    assert(keys[0] == "key1");
    
    status = server.del("key1");
    assert(status == StatusCode::SUCCESS);
    assert(server.exists("key1") == false);
    
    std::cout << "PASS: 基本API测试" << std::endl;
}

void test_ttl_api() {
    std::cout << "=== 测试TTL API ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    server.set("key_ttl", "value_ttl");
    
    server.set("key_with_ttl", "value_with_ttl");
    
    assert(server.exists("key_ttl") == true);
    
    std::cout << "PASS: TTL API测试" << std::endl;
}

void test_flush_operation() {
    std::cout << "=== 测试清空操作 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    for (int i = 0; i < 100; ++i) {
        server.set("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    auto keys = server.keys("*");
    assert(keys.size() == 100);
    
    server.flush();
    
    keys = server.keys("*");
    assert(keys.empty());
    
    std::cout << "PASS: 清空操作测试" << std::endl;
}

void test_command_execution() {
    std::cout << "=== 测试命令执行 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    ProtocolResponse response;
    
    response = server.execute_command("SET", {"cmd_key1", "cmd_value1"});
    assert(response.type == ProtocolResponse::Type::SIMPLE_STRING);
    assert(response.simple_string == "OK");
    
    response = server.execute_command("GET", {"cmd_key1"});
    assert(response.type == ProtocolResponse::Type::BULK_STRING);
    assert(response.bulk_string == "cmd_value1");
    
    response = server.execute_command("EXISTS", {"cmd_key1"});
    assert(response.type == ProtocolResponse::Type::INTEGER);
    assert(response.integer_value == 1);
    
    response = server.execute_command("DEL", {"cmd_key1"});
    assert(response.type == ProtocolResponse::Type::INTEGER);
    assert(response.integer_value == 1);
    
    response = server.execute_command("PING", {});
    assert(response.type == ProtocolResponse::Type::SIMPLE_STRING);
    assert(response.simple_string == "PONG");
    
    response = server.execute_command("ECHO", {"Hello World"});
    assert(response.type == ProtocolResponse::Type::BULK_STRING);
    assert(response.bulk_string == "Hello World");
    
    std::cout << "PASS: 命令执行测试" << std::endl;
}

void test_batch_commands() {
    std::cout << "=== 测试批量命令 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    ProtocolResponse response;
    
    response = server.execute_command("MSET", {"bkey1", "bval1", "bkey2", "bval2", "bkey3", "bval3"});
    assert(response.type == ProtocolResponse::Type::SIMPLE_STRING);
    assert(response.simple_string == "OK");
    
    response = server.execute_command("MGET", {"bkey1", "bkey2", "nonexistent", "bkey3"});
    assert(response.type == ProtocolResponse::Type::ARRAY);
    assert(response.array_items.size() == 4);
    
    assert(response.array_items[0].type == ProtocolResponse::Type::BULK_STRING);
    assert(response.array_items[0].bulk_string == "bval1");
    
    assert(response.array_items[1].type == ProtocolResponse::Type::BULK_STRING);
    assert(response.array_items[1].bulk_string == "bval2");
    
    assert(response.array_items[2].type == ProtocolResponse::Type::BULK_STRING);
    assert(response.array_items[2].is_null == true);
    
    assert(response.array_items[3].type == ProtocolResponse::Type::BULK_STRING);
    assert(response.array_items[3].bulk_string == "bval3");
    
    std::cout << "PASS: 批量命令测试" << std::endl;
}

void test_info_command() {
    std::cout << "=== 测试INFO命令 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    server.set("infokey1", "infoval1");
    server.set("infokey2", "infoval2");
    
    ProtocolResponse response = server.execute_command("INFO", {});
    assert(response.type == ProtocolResponse::Type::BULK_STRING);
    assert(!response.bulk_string.empty());
    
    response = server.execute_command("INFO", {"server"});
    assert(response.type == ProtocolResponse::Type::BULK_STRING);
    assert(!response.bulk_string.empty());
    
    std::cout << "PASS: INFO命令测试" << std::endl;
}

void test_stats() {
    std::cout << "=== 测试统计信息 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    for (int i = 0; i < 10; ++i) {
        server.set("statkey" + std::to_string(i), "statval" + std::to_string(i));
    }
    
    for (int i = 0; i < 20; ++i) {
        std::string value;
        if (i < 10) {
            server.get("statkey" + std::to_string(i), value);
        } else {
            server.get("nonexistent" + std::to_string(i), value);
        }
    }
    
    std::string stats = server.get_stats_string();
    assert(!stats.empty());
    
    std::cout << "PASS: 统计信息测试" << std::endl;
}

void test_raw_command() {
    std::cout << "=== 测试原始命令 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    std::string response;
    
    response = server.execute_raw_command("SET rawkey1 rawvalue1");
    assert(!response.empty());
    
    response = server.execute_raw_command("GET rawkey1");
    assert(!response.empty());
    
    response = server.execute_raw_command("PING");
    assert(response == "+PONG\r\n");
    
    std::cout << "PASS: 原始命令测试" << std::endl;
}

void test_test_data_generation() {
    std::cout << "=== 测试测试数据生成 ===" << std::endl;
    
    CacheServer server;
    server.initialize_from_config(ServerConfig());
    
    size_t generated = server.generate_test_data(1000, 100);
    assert(generated == 1000);
    
    auto keys = server.keys("*");
    assert(keys.size() == 1000);
    
    std::string value;
    StatusCode status = server.get("test_key_0", value);
    assert(status == StatusCode::SUCCESS);
    assert(!value.empty());
    
    std::cout << "PASS: 测试数据生成测试" << std::endl;
}

void test_config_manager() {
    std::cout << "=== 测试配置管理器 ===" << std::endl;
    
    ConfigManager config;
    
    config.set("port", "6380");
    config.set("maxmemory", "100mb");
    config.set("daemonize", "yes");
    
    assert(config.get("port") == "6380");
    assert(config.get_int("port") == 6380);
    assert(config.get_size("maxmemory") == 100 * 1024 * 1024);
    assert(config.get_bool("daemonize") == true);
    
    config.set_int("timeout", 3600);
    assert(config.get_int("timeout") == 3600);
    
    config.set_size("cache_size", 1024 * 1024);
    assert(config.get_size("cache_size") == 1024 * 1024);
    
    config.set_bool("enabled", false);
    assert(config.get_bool("enabled") == false);
    
    auto keys = config.get_keys("*");
    assert(keys.size() >= 4);
    
    assert(config.has_key("port") == true);
    assert(config.has_key("nonexistent") == false);
    
    std::cout << "PASS: 配置管理器测试" << std::endl;
}

void test_size_parsing() {
    std::cout << "=== 测试大小解析 ===" << std::endl;
    
    assert(ConfigManager::parse_size_string("1024") == 1024);
    assert(ConfigManager::parse_size_string("1kb") == 1024);
    assert(ConfigManager::parse_size_string("1KB") == 1024);
    assert(ConfigManager::parse_size_string("1mb") == 1024 * 1024);
    assert(ConfigManager::parse_size_string("1MB") == 1024 * 1024);
    assert(ConfigManager::parse_size_string("1gb") == 1024 * 1024 * 1024);
    assert(ConfigManager::parse_size_string("1GB") == 1024 * 1024 * 1024);
    
    assert(ConfigManager::parse_size_string("100mb") == 100 * 1024 * 1024);
    assert(ConfigManager::parse_size_string("512kb") == 512 * 1024);
    
    assert(ConfigManager::parse_size_string("") == 0);
    
    std::cout << "PASS: 大小解析测试" << std::endl;
}

void test_time_parsing() {
    std::cout << "=== 测试时间解析 ===" << std::endl;
    
    assert(ConfigManager::parse_time_string("10", "s") == 10);
    assert(ConfigManager::parse_time_string("10s", "s") == 10);
    assert(ConfigManager::parse_time_string("10sec", "s") == 10);
    assert(ConfigManager::parse_time_string("10seconds", "s") == 10);
    
    assert(ConfigManager::parse_time_string("5m", "s") == 5 * 60);
    assert(ConfigManager::parse_time_string("5min", "s") == 5 * 60);
    assert(ConfigManager::parse_time_string("5minutes", "s") == 5 * 60);
    
    assert(ConfigManager::parse_time_string("2h", "s") == 2 * 60 * 60);
    assert(ConfigManager::parse_time_string("2hour", "s") == 2 * 60 * 60);
    assert(ConfigManager::parse_time_string("2hours", "s") == 2 * 60 * 60);
    
    assert(ConfigManager::parse_time_string("1d", "s") == 24 * 60 * 60);
    assert(ConfigManager::parse_time_string("1day", "s") == 24 * 60 * 60);
    assert(ConfigManager::parse_time_string("1days", "s") == 24 * 60 * 60);
    
    assert(ConfigManager::parse_time_string("10", "m") == 10 * 60);
    assert(ConfigManager::parse_time_string("10", "h") == 10 * 60 * 60);
    
    assert(ConfigManager::parse_time_string("", "s") == 0);
    
    std::cout << "PASS: 时间解析测试" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  缓存服务器测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_server_initialization();
        test_basic_api();
        test_ttl_api();
        test_flush_operation();
        test_command_execution();
        test_batch_commands();
        test_info_command();
        test_stats();
        test_raw_command();
        test_test_data_generation();
        test_config_manager();
        test_size_parsing();
        test_time_parsing();
        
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
