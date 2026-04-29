/**
 * @file main.cpp
 * @brief 分布式缓存系统主程序入口
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件包含程序的主入口函数，处理命令行参数并启动服务器。
 */

#include "cache_server.h"
#include "config.h"
#include <iostream>
#include <csignal>
#include <thread>
#include <chrono>

namespace {
    volatile std::sig_atomic_t g_signal_received = 0;
    CacheServer* g_server_ptr = nullptr;
}

void signal_handler(int signal) {
    g_signal_received = signal;
    
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    
    if (g_server_ptr && g_server_ptr->is_running()) {
        g_server_ptr->shutdown(true);
    }
}

void setup_signal_handlers() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
#ifdef SIGBREAK
    std::signal(SIGBREAK, signal_handler);
#endif
}

void print_help() {
    std::cout << "分布式缓存系统 (Distributed Cache System)\n";
    std::cout << "用法: dcache [选项]\n\n";
    std::cout << "选项:\n";
    std::cout << "  -h, --help              显示此帮助信息\n";
    std::cout << "  -v, --version           显示版本信息\n";
    std::cout << "  -c, --config <文件>     指定配置文件路径\n";
    std::cout << "  -p, --port <端口>       指定监听端口 (默认: 6379)\n";
    std::cout << "  -b, --bind <地址>       指定绑定地址 (默认: 0.0.0.0)\n";
    std::cout << "  --maxmemory <大小>      指定最大内存 (如: 100mb, 1gb)\n";
    std::cout << "  --daemonize             以守护进程方式运行\n";
    std::cout << "  --logfile <文件>        指定日志文件路径\n";
    std::cout << "  --loglevel <级别>       指定日志级别 (debug, info, warning, error)\n";
    std::cout << "  --appendonly            启用AOF持久化\n";
    std::cout << "  --cluster-enabled       启用集群模式\n";
    std::cout << "  --warm-rdb <文件>       从RDB文件预热缓存\n";
    std::cout << "  --warm-csv <文件>       从CSV文件预热缓存\n";
    std::cout << "  --test-data <数量>      生成指定数量的测试数据\n";
    std::cout << "\n示例:\n";
    std::cout << "  dcache                                  # 使用默认配置启动\n";
    std::cout << "  dcache -p 6380 --maxmemory 500mb       # 监听6380端口，最大内存500MB\n";
    std::cout << "  dcache -c dcache.conf                   # 使用配置文件\n";
    std::cout << "  dcache --warm-rdb dump.rdb             # 从RDB文件恢复数据\n";
    std::cout << "  dcache --test-data 10000               # 生成10000条测试数据\n";
    std::cout << std::endl;
}

void print_version() {
    std::cout << "分布式缓存系统 (Distributed Cache System)\n";
    std::cout << "版本: 1.0.0\n";
    std::cout << "作者: Distributed Cache System Team\n";
    std::cout << "特性:\n";
    std::cout << "  - 键值对存储 (SET, GET, DEL, EXISTS)\n";
    std::cout << "  - LRU/LFU 缓存淘汰策略\n";
    std::cout << "  - 缓存过期淘汰\n";
    std::cout << "  - 并发安全访问 (读写锁)\n";
    std::cout << "  - RDB/AOF 数据持久化\n";
    std::cout << "  - 缓存预热\n";
    std::cout << "  - 集群支持\n";
    std::cout << "  - 状态监控\n";
    std::cout << "  - 权限分级 (GUEST, USER, ADMIN, SUPER_ADMIN)\n";
    std::cout << std::endl;
}

int main(int argc, char* argv[]) {
    setup_signal_handlers();
    
    std::string config_file;
    uint16_t port = DEFAULT_PORT;
    std::string bind_address = "0.0.0.0";
    size_t max_memory = DEFAULT_MAX_MEMORY;
    bool daemonize = false;
    std::string logfile;
    std::string loglevel = "info";
    bool appendonly = false;
    bool cluster_enabled = false;
    std::string warm_rdb;
    std::string warm_csv;
    size_t test_data_count = 0;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            print_help();
            return 0;
        } else if (arg == "-v" || arg == "--version") {
            print_version();
            return 0;
        } else if (arg == "-c" || arg == "--config") {
            if (i + 1 < argc) {
                config_file = argv[++i];
            }
        } else if (arg == "-p" || arg == "--port") {
            if (i + 1 < argc) {
                try {
                    port = static_cast<uint16_t>(std::stoi(argv[++i]));
                } catch (...) {
                    std::cerr << "错误: 无效的端口号" << std::endl;
                    return 1;
                }
            }
        } else if (arg == "-b" || arg == "--bind") {
            if (i + 1 < argc) {
                bind_address = argv[++i];
            }
        } else if (arg == "--maxmemory") {
            if (i + 1 < argc) {
                max_memory = ConfigManager::parse_size_string(argv[++i]);
            }
        } else if (arg == "--daemonize") {
            daemonize = true;
        } else if (arg == "--logfile") {
            if (i + 1 < argc) {
                logfile = argv[++i];
            }
        } else if (arg == "--loglevel") {
            if (i + 1 < argc) {
                loglevel = argv[++i];
            }
        } else if (arg == "--appendonly") {
            appendonly = true;
        } else if (arg == "--cluster-enabled") {
            cluster_enabled = true;
        } else if (arg == "--warm-rdb") {
            if (i + 1 < argc) {
                warm_rdb = argv[++i];
            }
        } else if (arg == "--warm-csv") {
            if (i + 1 < argc) {
                warm_csv = argv[++i];
            }
        } else if (arg == "--test-data") {
            if (i + 1 < argc) {
                try {
                    test_data_count = static_cast<size_t>(std::stoull(argv[++i]));
                } catch (...) {
                    std::cerr << "错误: 无效的测试数据数量" << std::endl;
                    return 1;
                }
            }
        }
    }
    
    if (!logfile.empty()) {
        Logger::get_instance().set_log_file(logfile);
    }
    
    LogLevel level = LogLevel::INFO;
    std::string lower_level = loglevel;
    std::transform(lower_level.begin(), lower_level.end(), lower_level.begin(), ::tolower);
    if (lower_level == "debug") level = LogLevel::DEBUG;
    else if (lower_level == "info") level = LogLevel::INFO;
    else if (lower_level == "warning") level = LogLevel::WARNING;
    else if (lower_level == "error") level = LogLevel::ERROR;
    else if (lower_level == "fatal") level = LogLevel::FATAL;
    Logger::get_instance().set_min_level(level);
    
    std::cout << "============================================" << std::endl;
    std::cout << "  分布式缓存系统 (Distributed Cache System)" << std::endl;
    std::cout << "  版本: 1.0.0" << std::endl;
    std::cout << "============================================" << std::endl;
    
    CacheServer server;
    g_server_ptr = &server;
    
    ServerConfig config;
    config.port = port;
    config.bind_address = bind_address;
    config.maxmemory = max_memory;
    config.daemonize = daemonize ? "yes" : "no";
    config.logfile = logfile;
    config.loglevel = loglevel;
    config.appendonly = appendonly ? "yes" : "no";
    config.cluster_enabled = cluster_enabled ? "yes" : "no";
    
    if (!config_file.empty()) {
        LOG_INFO("Loading config from: " + config_file);
        if (!server.initialize(config_file)) {
            std::cerr << "错误: 无法初始化服务器" << std::endl;
            return 1;
        }
    } else {
        if (!server.initialize_from_config(config)) {
            std::cerr << "错误: 无法初始化服务器" << std::endl;
            return 1;
        }
    }
    
    if (cluster_enabled) {
        server.enable_cluster();
    }
    
    if (!warm_rdb.empty()) {
        LOG_INFO("Warming cache from RDB: " + warm_rdb);
        size_t loaded = server.warm_from_rdb(warm_rdb);
        std::cout << "从RDB文件加载了 " << loaded << " 条记录" << std::endl;
    }
    
    if (!warm_csv.empty()) {
        LOG_INFO("Warming cache from CSV: " + warm_csv);
        size_t loaded = server.warm_from_csv(warm_csv);
        std::cout << "从CSV文件加载了 " << loaded << " 条记录" << std::endl;
    }
    
    if (test_data_count > 0) {
        LOG_INFO("Generating test data: " + std::to_string(test_data_count));
        std::cout << "正在生成 " << test_data_count << " 条测试数据..." << std::endl;
        size_t generated = server.generate_test_data(test_data_count, 100);
        std::cout << "已生成 " << generated << " 条测试数据" << std::endl;
    }
    
    server.start();
    
    std::cout << "\n服务器已启动, 监听端口: " << port << std::endl;
    std::cout << "按 Ctrl+C 停止服务器" << std::endl;
    std::cout << "\n可用命令示例:" << std::endl;
    std::cout << "  SET key value      - 设置键值对" << std::endl;
    std::cout << "  GET key            - 获取值" << std::endl;
    std::cout << "  DEL key            - 删除键" << std::endl;
    std::cout << "  EXISTS key         - 检查键是否存在" << std::endl;
    std::cout << "  KEYS *             - 列出所有键" << std::endl;
    std::cout << "  INFO               - 查看服务器信息" << std::endl;
    std::cout << "  PING               - 测试连接" << std::endl;
    std::cout << "  SHUTDOWN           - 关闭服务器" << std::endl;
    std::cout << std::endl;
    
    LOG_INFO("Server started on port " + std::to_string(port));
    
    while (server.is_running() && g_signal_received == 0) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    if (server.is_running()) {
        server.shutdown(true);
    }
    
    std::cout << "\n服务器已关闭" << std::endl;
    LOG_INFO("Server shutdown complete");
    
    return 0;
}
