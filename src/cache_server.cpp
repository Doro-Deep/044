/**
 * @file cache_server.cpp
 * @brief 缓存服务器主类实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "cache_server.h"
#include <sstream>
#include <algorithm>

std::unique_ptr<CacheServer> ServerSingleton::instance_;
std::once_flag ServerSingleton::init_flag_;

CacheServer::CacheServer()
    : running_(false),
      shutting_down_(false),
      worker_thread_count_(4) {
    
    CommandPermissionMapper::initialize();
}

CacheServer::~CacheServer() {
    stop();
}

void CacheServer::register_command_handlers() {
    command_handlers_["PING"] = [this](CommandContext& ctx) { return handle_ping(ctx); };
    command_handlers_["SET"] = [this](CommandContext& ctx) { return handle_set(ctx); };
    command_handlers_["GET"] = [this](CommandContext& ctx) { return handle_get(ctx); };
    command_handlers_["DEL"] = [this](CommandContext& ctx) { return handle_del(ctx); };
    command_handlers_["EXISTS"] = [this](CommandContext& ctx) { return handle_exists(ctx); };
    command_handlers_["MSET"] = [this](CommandContext& ctx) { return handle_mset(ctx); };
    command_handlers_["MGET"] = [this](CommandContext& ctx) { return handle_mget(ctx); };
    command_handlers_["EXPIRE"] = [this](CommandContext& ctx) { return handle_expire(ctx); };
    command_handlers_["TTL"] = [this](CommandContext& ctx) { return handle_ttl(ctx); };
    command_handlers_["PERSIST"] = [this](CommandContext& ctx) { return handle_persist(ctx); };
    command_handlers_["KEYS"] = [this](CommandContext& ctx) { return handle_keys(ctx); };
    command_handlers_["DBSIZE"] = [this](CommandContext& ctx) { return handle_dbsize(ctx); };
    command_handlers_["FLUSHDB"] = [this](CommandContext& ctx) { return handle_flushdb(ctx); };
    command_handlers_["FLUSHALL"] = [this](CommandContext& ctx) { return handle_flushdb(ctx); };
    command_handlers_["INFO"] = [this](CommandContext& ctx) { return handle_info(ctx); };
    command_handlers_["AUTH"] = [this](CommandContext& ctx) { return handle_auth(ctx); };
    command_handlers_["LOGIN"] = [this](CommandContext& ctx) { return handle_login(ctx); };
    command_handlers_["LOGOUT"] = [this](CommandContext& ctx) { return handle_logout(ctx); };
    command_handlers_["WHOAMI"] = [this](CommandContext& ctx) { return handle_whoami(ctx); };
    command_handlers_["SAVE"] = [this](CommandContext& ctx) { return handle_save(ctx); };
    command_handlers_["BGSAVE"] = [this](CommandContext& ctx) { return handle_bgsave(ctx); };
    command_handlers_["LASTSAVE"] = [this](CommandContext& ctx) { return handle_lastsave(ctx); };
    command_handlers_["CONFIG"] = [this](CommandContext& ctx) { return handle_config_get(ctx); };
    command_handlers_["CONFIG GET"] = [this](CommandContext& ctx) { return handle_config_get(ctx); };
    command_handlers_["CONFIG SET"] = [this](CommandContext& ctx) { return handle_config_set(ctx); };
    command_handlers_["SHUTDOWN"] = [this](CommandContext& ctx) { return handle_shutdown(ctx); };
    command_handlers_["QUIT"] = [this](CommandContext& ctx) { return handle_quit(ctx); };
    command_handlers_["TIME"] = [this](CommandContext& ctx) { return handle_time(ctx); };
    command_handlers_["ECHO"] = [this](CommandContext& ctx) { return handle_echo(ctx); };
    command_handlers_["SELECT"] = [this](CommandContext& ctx) { return handle_select(ctx); };
    command_handlers_["SLOWLOG"] = [this](CommandContext& ctx) { return handle_slowlog(ctx); };
}

void CacheServer::worker_thread_loop() {
    while (running_) {
        std::unique_lock<std::mutex> lock(task_mutex_);
        
        task_cv_.wait(lock, [this]() {
            return !task_queue_.empty() || !running_;
        });
        
        if (!running_) break;
        
        if (task_queue_.empty()) continue;
        
        Task task = std::move(task_queue_.front());
        task_queue_.pop();
        lock.unlock();
        
        if (!task.data.empty()) {
            std::string command;
            std::vector<std::string> args;
            
            size_t parsed = ProtocolParser::parse_request(task.data, command, args);
            if (parsed > 0) {
                CommandContext ctx(task.client, command, args);
                process_command(ctx);
                
                std::string response = ProtocolParser::serialize_response(ctx.response);
                
                if (task.client) {
                    task.client->write_buffer += response;
                }
            }
        }
    }
}

void CacheServer::process_command(CommandContext& ctx) {
    std::string upper_cmd = ctx.command;
    std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
    
    if (ctx.client) {
        ctx.client->last_activity = CacheEntry::get_current_timestamp_seconds();
        ctx.client->commands_processed++;
    }
    
    stats_.total_commands++;
    
    if (upper_cmd == "CONFIG" && !ctx.args.empty()) {
        std::string sub_cmd = ctx.args[0];
        std::transform(sub_cmd.begin(), sub_cmd.end(), sub_cmd.begin(), ::toupper);
        upper_cmd = "CONFIG " + sub_cmd;
        ctx.args.erase(ctx.args.begin());
    }
    
    if (!check_permission(ctx)) {
        ctx.response = ProtocolResponse::error("NOAUTH Authentication required or permission denied");
        return;
    }
    
    auto it = command_handlers_.find(upper_cmd);
    if (it != command_handlers_.end()) {
        ctx.response = it->second(ctx);
    } else {
        ctx.response = ProtocolResponse::error("ERR unknown command '" + ctx.command + "'");
    }
    
    if (monitor_) {
        monitor_->record_command(ctx.command, 0);
    }
}

bool CacheServer::check_permission(CommandContext& ctx) {
    if (!auth_) return true;
    
    std::string session_id;
    if (ctx.client) {
        session_id = ctx.client->session_id;
    }
    
    std::string upper_cmd = ctx.command;
    std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
    
    if (upper_cmd == "AUTH" || upper_cmd == "LOGIN" || upper_cmd == "PING" || upper_cmd == "QUIT") {
        return true;
    }
    
    if (!session_id.empty()) {
        if (auth_->validate_session(session_id)) {
            return auth_->check_permission(session_id, ctx.command);
        }
    }
    
    if (server_config_.requirepass.empty()) {
        return true;
    }
    
    if (ctx.client && ctx.client->is_authenticated) {
        return true;
    }
    
    return false;
}

void CacheServer::update_stats_after_command(const std::string& command, bool success) {
    std::string upper = command;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    
    if (upper == "GET" || upper == "MGET") {
        if (success) {
            stats_.keyspace_hits++;
        } else {
            stats_.keyspace_misses++;
        }
    }
}

bool CacheServer::initialize(const std::string& config_file) {
    config_file_ = config_file;
    
    config_ = std::make_unique<ConfigManager>();
    
    if (!config_file.empty()) {
        config_->load_from_file(config_file);
    }
    
    server_config_ = config_->get_server_config();
    
    return initialize_from_config(server_config_);
}

bool CacheServer::initialize_from_config(const ServerConfig& config) {
    server_config_ = config;
    
    EvictionPolicy policy = EvictionPolicy::LRU;
    if (config.maxmemory_policy == "allkeys-lfu" || config.maxmemory_policy == "volatile-lfu") {
        policy = EvictionPolicy::LFU;
    }
    
    cache_ = std::make_unique<ThreadSafeCache>(
        policy,
        config.maxmemory > 0 ? config.maxmemory : DEFAULT_MAX_MEMORY,
        DEFAULT_MAX_ENTRIES,
        true,
        1000
    );
    
    PersistenceMode mode = PersistenceMode::RDB;
    if (config.appendonly == "yes") {
        mode = PersistenceMode::AOF;
    }
    
    persistence_ = std::make_unique<PersistenceManager>(cache_.get(), mode);
    
    auth_ = std::make_unique<AuthManager>();
    auth_->create_default_admin();
    auth_->create_default_guest();
    
    if (!config.requirepass.empty()) {
        auth_->create_user("default", config.requirepass, PermissionLevel::ADMIN);
    }
    
    monitor_ = std::make_unique<MonitorManager>(&stats_);
    
    if (config.cluster_enabled == "yes") {
        cluster_ = std::make_unique<ClusterManager>(
            config.bind_address.empty() ? "127.0.0.1" : config.bind_address,
            config.port > 0 ? config.port : DEFAULT_PORT,
            NodeType::MASTER
        );
    }
    
    warmer_ = std::make_unique<CacheWarmer>(cache_.get(), persistence_.get());
    
    register_command_handlers();
    
    LOG_INFO("Cache server initialized");
    return true;
}

void CacheServer::start() {
    if (running_) return;
    
    running_ = true;
    
    if (cache_) {
        cache_->start_cleanup_thread();
    }
    
    if (persistence_) {
        persistence_->start();
    }
    
    if (monitor_) {
        monitor_->start();
    }
    
    if (cluster_) {
        cluster_->start();
    }
    
    for (size_t i = 0; i < worker_thread_count_; ++i) {
        worker_threads_.push_back(std::make_unique<std::thread>(
            &CacheServer::worker_thread_loop, this
        ));
    }
    
    server_ = std::make_unique<TCPServer>(
        server_config_.bind_address.empty() ? "0.0.0.0" : server_config_.bind_address,
        server_config_.port > 0 ? server_config_.port : DEFAULT_PORT,
        server_config_.maxclients > 0 ? server_config_.maxclients : 10000
    );
    
    server_->start();
    
    LOG_INFO("Cache server started on port " + std::to_string(server_config_.port));
}

void CacheServer::stop() {
    if (!running_) return;
    
    shutting_down_ = true;
    running_ = false;
    
    task_cv_.notify_all();
    
    for (auto& thread : worker_threads_) {
        if (thread && thread->joinable()) {
            thread->join();
        }
    }
    worker_threads_.clear();
    
    if (server_) {
        server_->stop();
    }
    
    if (cluster_) {
        cluster_->stop();
    }
    
    if (monitor_) {
        monitor_->stop();
    }
    
    if (persistence_) {
        persistence_->stop();
    }
    
    if (cache_) {
        cache_->stop_cleanup_thread();
    }
    
    shutting_down_ = false;
    
    LOG_INFO("Cache server stopped");
}

void CacheServer::shutdown(bool save) {
    if (save && persistence_) {
        persistence_->shutdown_save();
    }
    
    stop();
}

StatusCode CacheServer::set(const std::string& key, const std::string& value, int64_t ttl) {
    if (!cache_) return StatusCode::UNKNOWN_ERROR;
    return cache_->set(key, value, ttl);
}

StatusCode CacheServer::get(const std::string& key, std::string& value) {
    if (!cache_) return StatusCode::UNKNOWN_ERROR;
    return cache_->get(key, value);
}

StatusCode CacheServer::del(const std::string& key) {
    if (!cache_) return StatusCode::UNKNOWN_ERROR;
    return cache_->del(key);
}

bool CacheServer::exists(const std::string& key) {
    if (!cache_) return false;
    return cache_->exists(key);
}

std::vector<std::string> CacheServer::keys(const std::string& pattern) {
    if (!cache_) return {};
    return cache_->keys(pattern);
}

void CacheServer::flush() {
    if (!cache_) return;
    cache_->flush();
}

bool CacheServer::save_rdb(bool async) {
    if (!persistence_) return false;
    
    if (async) {
        persistence_->save_rdb_async();
        return true;
    } else {
        return persistence_->save_rdb_sync();
    }
}

bool CacheServer::load_rdb(const std::string& filename) {
    if (!persistence_) return false;
    return persistence_->load_rdb(filename);
}

bool CacheServer::load_aof(const std::string& filename) {
    if (!persistence_) return false;
    return persistence_->load_aof(filename);
}

void CacheServer::enable_cluster() {
    if (!cluster_) {
        cluster_ = std::make_unique<ClusterManager>(
            server_config_.bind_address.empty() ? "127.0.0.1" : server_config_.bind_address,
            server_config_.port > 0 ? server_config_.port : DEFAULT_PORT,
            NodeType::MASTER
        );
    }
}

StatusCode CacheServer::join_cluster(const std::string& host, uint16_t port) {
    if (!cluster_) {
        enable_cluster();
    }
    
    if (!cluster_->is_running()) {
        cluster_->start();
    }
    
    return cluster_->cluster_meet(host, port);
}

size_t CacheServer::warm_from_rdb(const std::string& filename) {
    if (!warmer_) return 0;
    return warmer_->warm_from_rdb(filename);
}

size_t CacheServer::warm_from_csv(const std::string& filename, int64_t default_ttl) {
    if (!warmer_) return 0;
    return warmer_->warm_from_csv(filename, default_ttl);
}

size_t CacheServer::generate_test_data(size_t count, size_t value_size, int64_t ttl) {
    if (!warmer_) return 0;
    return warmer_->generate_test_data(count, value_size, ttl);
}

std::string CacheServer::get_stats_string() {
    std::stringstream ss;
    
    if (cache_) {
        ss << cache_->to_string() << "\n";
    }
    
    if (persistence_) {
        ss << persistence_->get_stats() << "\n";
    }
    
    if (auth_) {
        ss << auth_->get_stats() << "\n";
    }
    
    if (cluster_) {
        ss << cluster_->get_stats() << "\n";
    }
    
    return ss.str();
}

std::string CacheServer::get_info_string(const std::string& section) {
    if (monitor_) {
        return monitor_->get_info(section);
    }
    return "";
}

ProtocolResponse CacheServer::execute_command(const std::string& command,
                                               const std::vector<std::string>& args,
                                               std::shared_ptr<ClientConnection> client) {
    CommandContext ctx(client, command, args);
    process_command(ctx);
    return ctx.response;
}

std::string CacheServer::execute_raw_command(const std::string& raw_command) {
    std::string command;
    std::vector<std::string> args;
    
    size_t parsed = ProtocolParser::parse_request(raw_command, command, args);
    if (parsed == 0) {
        ProtocolParser::parse_simple_command(raw_command, command, args);
    }
    
    ProtocolResponse response = execute_command(command, args);
    return ProtocolParser::serialize_response(response);
}

// ==================== 命令处理器实现 ====================

ProtocolResponse CacheServer::handle_ping(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::simple_string("PONG");
    }
    return ProtocolResponse::bulk_string(ctx.args[0]);
}

ProtocolResponse CacheServer::handle_set(CommandContext& ctx) {
    if (ctx.args.size() < 2) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'set' command");
    }
    
    const std::string& key = ctx.args[0];
    const std::string& value = ctx.args[1];
    int64_t ttl = DEFAULT_TTL;
    
    for (size_t i = 2; i < ctx.args.size(); i += 2) {
        std::string opt = ctx.args[i];
        std::transform(opt.begin(), opt.end(), opt.begin(), ::toupper);
        
        if (opt == "EX" && i + 1 < ctx.args.size()) {
            try {
                ttl = std::stoll(ctx.args[i + 1]);
            } catch (...) {}
        } else if (opt == "PX" && i + 1 < ctx.args.size()) {
            try {
                ttl = std::stoll(ctx.args[i + 1]) / 1000;
            } catch (...) {}
        }
    }
    
    StatusCode status = cache_->set(key, value, ttl);
    
    if (cluster_ && cluster_->get_node_for_key(key) == cluster_->get_node_id()) {
        cluster_->sync_to_slaves(key, value, ttl);
    }
    
    if (status == StatusCode::SUCCESS) {
        stats_.set_commands++;
        return ProtocolResponse::simple_string("OK");
    }
    
    return ProtocolResponse::error("ERR failed to set key");
}

ProtocolResponse CacheServer::handle_get(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'get' command");
    }
    
    std::string value;
    StatusCode status = cache_->get(ctx.args[0], value);
    stats_.get_commands++;
    
    if (status == StatusCode::SUCCESS) {
        stats_.keyspace_hits++;
        return ProtocolResponse::bulk_string(value);
    } else if (status == StatusCode::EXPIRED) {
        stats_.keyspace_misses++;
        stats_.expired_keys++;
    } else {
        stats_.keyspace_misses++;
    }
    
    return ProtocolResponse::null_bulk_string();
}

ProtocolResponse CacheServer::handle_del(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::integer(0);
    }
    
    size_t deleted = 0;
    for (const auto& key : ctx.args) {
        if (cache_->del(key) == StatusCode::SUCCESS) {
            deleted++;
            stats_.del_commands++;
        }
    }
    
    return ProtocolResponse::integer(static_cast<int64_t>(deleted));
}

ProtocolResponse CacheServer::handle_exists(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::integer(0);
    }
    
    size_t count = 0;
    for (const auto& key : ctx.args) {
        if (cache_->exists(key)) {
            count++;
        }
    }
    
    return ProtocolResponse::integer(static_cast<int64_t>(count));
}

ProtocolResponse CacheServer::handle_mset(CommandContext& ctx) {
    if (ctx.args.size() < 2 || ctx.args.size() % 2 != 0) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'mset' command");
    }
    
    std::unordered_map<std::string, std::string> kv;
    for (size_t i = 0; i < ctx.args.size(); i += 2) {
        kv[ctx.args[i]] = ctx.args[i + 1];
    }
    
    cache_->mset(kv);
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_mget(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::array({});
    }
    
    std::unordered_map<std::string, std::string> values;
    cache_->mget(ctx.args, values);
    
    std::vector<ProtocolResponse> responses;
    for (const auto& key : ctx.args) {
        auto it = values.find(key);
        if (it != values.end()) {
            responses.push_back(ProtocolResponse::bulk_string(it->second));
        } else {
            responses.push_back(ProtocolResponse::null_bulk_string());
        }
    }
    
    return ProtocolResponse::array(responses);
}

ProtocolResponse CacheServer::handle_expire(CommandContext& ctx) {
    if (ctx.args.size() < 2) {
        return ProtocolResponse::integer(0);
    }
    
    int64_t ttl;
    try {
        ttl = std::stoll(ctx.args[1]);
    } catch (...) {
        return ProtocolResponse::integer(0);
    }
    
    StatusCode status = cache_->expire(ctx.args[0], ttl);
    return ProtocolResponse::integer(status == StatusCode::SUCCESS ? 1 : 0);
}

ProtocolResponse CacheServer::handle_ttl(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::integer(-2);
    }
    
    int64_t ttl = cache_->ttl(ctx.args[0]);
    return ProtocolResponse::integer(ttl);
}

ProtocolResponse CacheServer::handle_persist(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::integer(0);
    }
    
    StatusCode status = cache_->persist(ctx.args[0]);
    return ProtocolResponse::integer(status == StatusCode::SUCCESS ? 1 : 0);
}

ProtocolResponse CacheServer::handle_keys(CommandContext& ctx) {
    std::string pattern = ctx.args.empty() ? "*" : ctx.args[0];
    std::vector<std::string> keys = cache_->keys(pattern);
    
    std::vector<ProtocolResponse> responses;
    for (const auto& key : keys) {
        responses.push_back(ProtocolResponse::bulk_string(key));
    }
    
    return ProtocolResponse::array(responses);
}

ProtocolResponse CacheServer::handle_dbsize(CommandContext& ctx) {
    return ProtocolResponse::integer(static_cast<int64_t>(cache_->count()));
}

ProtocolResponse CacheServer::handle_flushdb(CommandContext& ctx) {
    cache_->flush();
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_info(CommandContext& ctx) {
    std::string section = ctx.args.empty() ? "all" : ctx.args[0];
    std::string info = get_info_string(section);
    return ProtocolResponse::bulk_string(info);
}

ProtocolResponse CacheServer::handle_auth(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'auth' command");
    }
    
    if (server_config_.requirepass.empty()) {
        return ProtocolResponse::simple_string("OK");
    }
    
    if (ctx.args[0] == server_config_.requirepass) {
        if (ctx.client) {
            ctx.client->is_authenticated = true;
        }
        return ProtocolResponse::simple_string("OK");
    }
    
    return ProtocolResponse::error("ERR invalid password");
}

ProtocolResponse CacheServer::handle_login(CommandContext& ctx) {
    if (ctx.args.size() < 2) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'login' command");
    }
    
    std::string client_ip;
    if (ctx.client) {
        client_ip = ctx.client->host;
    }
    
    std::string session_id = auth_->login(ctx.args[0], ctx.args[1], client_ip);
    
    if (session_id.empty()) {
        return ProtocolResponse::error("ERR invalid username or password");
    }
    
    if (ctx.client) {
        ctx.client->session_id = session_id;
        ctx.client->username = ctx.args[0];
        ctx.client->is_authenticated = true;
    }
    
    return ProtocolResponse::bulk_string(session_id);
}

ProtocolResponse CacheServer::handle_logout(CommandContext& ctx) {
    if (!ctx.client || ctx.client->session_id.empty()) {
        return ProtocolResponse::simple_string("OK");
    }
    
    auth_->logout(ctx.client->session_id);
    ctx.client->session_id = "";
    ctx.client->username = "";
    ctx.client->is_authenticated = false;
    
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_whoami(CommandContext& ctx) {
    if (!ctx.client || ctx.client->session_id.empty()) {
        return ProtocolResponse::null_bulk_string();
    }
    
    return ProtocolResponse::bulk_string(ctx.client->username);
}

ProtocolResponse CacheServer::handle_save(CommandContext& ctx) {
    if (!persistence_) {
        return ProtocolResponse::error("ERR persistence not enabled");
    }
    
    if (persistence_->save_rdb_sync()) {
        return ProtocolResponse::simple_string("OK");
    }
    
    return ProtocolResponse::error("ERR failed to save");
}

ProtocolResponse CacheServer::handle_bgsave(CommandContext& ctx) {
    if (!persistence_) {
        return ProtocolResponse::error("ERR persistence not enabled");
    }
    
    persistence_->save_rdb_async();
    return ProtocolResponse::simple_string("Background saving started");
}

ProtocolResponse CacheServer::handle_lastsave(CommandContext& ctx) {
    return ProtocolResponse::integer(CacheEntry::get_current_timestamp_seconds());
}

ProtocolResponse CacheServer::handle_config_get(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::array({});
    }
    
    std::string pattern = ctx.args[0];
    std::vector<std::string> keys = config_->get_keys(pattern);
    
    std::vector<ProtocolResponse> responses;
    for (const auto& key : keys) {
        responses.push_back(ProtocolResponse::bulk_string(key));
        responses.push_back(ProtocolResponse::bulk_string(config_->get(key)));
    }
    
    return ProtocolResponse::array(responses);
}

ProtocolResponse CacheServer::handle_config_set(CommandContext& ctx) {
    if (ctx.args.size() < 2) {
        return ProtocolResponse::error("ERR wrong number of arguments for 'config set' command");
    }
    
    config_->set(ctx.args[0], ctx.args[1]);
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_shutdown(CommandContext& ctx) {
    bool save = true;
    if (!ctx.args.empty()) {
        std::string arg = ctx.args[0];
        std::transform(arg.begin(), arg.end(), arg.begin(), ::toupper);
        if (arg == "NOSAVE") {
            save = false;
        }
    }
    
    shutdown(save);
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_quit(CommandContext& ctx) {
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_time(CommandContext& ctx) {
    int64_t now = CacheEntry::get_current_timestamp_seconds();
    int64_t microseconds = 0;
    
    std::vector<ProtocolResponse> responses;
    responses.push_back(ProtocolResponse::bulk_string(std::to_string(now)));
    responses.push_back(ProtocolResponse::bulk_string(std::to_string(microseconds)));
    
    return ProtocolResponse::array(responses);
}

ProtocolResponse CacheServer::handle_echo(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::bulk_string("");
    }
    return ProtocolResponse::bulk_string(ctx.args[0]);
}

ProtocolResponse CacheServer::handle_select(CommandContext& ctx) {
    return ProtocolResponse::simple_string("OK");
}

ProtocolResponse CacheServer::handle_slowlog(CommandContext& ctx) {
    if (ctx.args.empty()) {
        return ProtocolResponse::array({});
    }
    
    std::string sub_cmd = ctx.args[0];
    std::transform(sub_cmd.begin(), sub_cmd.end(), sub_cmd.begin(), ::toupper);
    
    if (sub_cmd == "LEN") {
        return ProtocolResponse::integer(static_cast<int64_t>(monitor_->get_slow_log_len()));
    } else if (sub_cmd == "GET") {
        int64_t count = -1;
        if (ctx.args.size() >= 2) {
            try {
                count = std::stoll(ctx.args[1]);
            } catch (...) {}
        }
        
        std::vector<SlowLogEntry> entries = monitor_->get_slow_log(count);
        
        std::vector<ProtocolResponse> responses;
        for (const auto& entry : entries) {
            std::vector<ProtocolResponse> entry_resp;
            entry_resp.push_back(ProtocolResponse::integer(entry.id));
            entry_resp.push_back(ProtocolResponse::integer(entry.timestamp));
            entry_resp.push_back(ProtocolResponse::integer(entry.execution_time_us));
            
            std::vector<ProtocolResponse> cmd_resp;
            cmd_resp.push_back(ProtocolResponse::bulk_string(entry.command));
            for (const auto& arg : entry.args) {
                cmd_resp.push_back(ProtocolResponse::bulk_string(arg));
            }
            entry_resp.push_back(ProtocolResponse::array(cmd_resp));
            
            responses.push_back(ProtocolResponse::array(entry_resp));
        }
        
        return ProtocolResponse::array(responses);
    } else if (sub_cmd == "RESET") {
        monitor_->reset_slow_log();
        return ProtocolResponse::simple_string("OK");
    }
    
    return ProtocolResponse::array({});
}
