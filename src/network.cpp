/**
 * @file network.cpp
 * @brief 网络通信实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "network.h"
#include <sstream>

size_t ProtocolParser::parse_request(const std::string& data,
                                        std::string& command,
                                        std::vector<std::string>& args) {
    if (data.empty()) return 0;
    
    if (data[0] == '*') {
        size_t pos = 0;
        size_t end = data.find("\r\n", pos);
        if (end == std::string::npos) return 0;
        
        std::string count_str = data.substr(1, end - 1);
        size_t argc;
        try {
            argc = std::stoull(count_str);
        } catch (...) {
            return 0;
        }
        
        pos = end + 2;
        args.clear();
        
        for (size_t i = 0; i < argc; ++i) {
            if (data[pos] != '$') return 0;
            
            end = data.find("\r\n", pos);
            if (end == std::string::npos) return 0;
            
            std::string len_str = data.substr(pos + 1, end - pos - 1);
            size_t len;
            try {
                len = std::stoull(len_str);
            } catch (...) {
                return 0;
            }
            
            pos = end + 2;
            if (pos + len + 2 > data.size()) return 0;
            
            std::string arg = data.substr(pos, len);
            args.push_back(arg);
            
            pos += len + 2;
        }
        
        if (!args.empty()) {
            command = args[0];
            std::transform(command.begin(), command.end(), command.begin(), ::toupper);
            args.erase(args.begin());
        }
        
        return pos;
    } else {
        size_t end = data.find("\r\n");
        if (end == std::string::npos) {
            end = data.find('\n');
            if (end == std::string::npos) return 0;
        }
        
        std::string line = data.substr(0, end);
        if (!parse_simple_command(line, command, args)) {
            return 0;
        }
        
        return end + (data[end] == '\r' ? 2 : 1);
    }
}

std::string ProtocolParser::serialize_response(const ProtocolResponse& response) {
    std::stringstream ss;
    
    switch (response.type) {
        case ProtocolResponse::Type::SIMPLE_STRING:
            ss << "+" << response.simple_string << "\r\n";
            break;
            
        case ProtocolResponse::Type::ERROR:
            ss << "-" << response.error_message << "\r\n";
            break;
            
        case ProtocolResponse::Type::INTEGER:
            ss << ":" << response.integer_value << "\r\n";
            break;
            
        case ProtocolResponse::Type::BULK_STRING:
            if (response.is_null) {
                ss << "$-1\r\n";
            } else {
                ss << "$" << response.bulk_string.size() << "\r\n"
                   << response.bulk_string << "\r\n";
            }
            break;
            
        case ProtocolResponse::Type::ARRAY:
            if (response.is_null) {
                ss << "*-1\r\n";
            } else {
                ss << "*" << response.array_items.size() << "\r\n";
                for (const auto& item : response.array_items) {
                    ss << serialize_response(item);
                }
            }
            break;
            
        case ProtocolResponse::Type::NIL:
            ss << "$-1\r\n";
            break;
    }
    
    return ss.str();
}

bool ProtocolParser::parse_simple_command(const std::string& line,
                                             std::string& command,
                                             std::vector<std::string>& args) {
    args.clear();
    
    std::istringstream iss(line);
    std::string token;
    
    if (!(iss >> command)) {
        return false;
    }
    
    std::transform(command.begin(), command.end(), command.begin(), ::toupper);
    
    while (iss >> token) {
        args.push_back(token);
    }
    
    return true;
}

ProtocolCommand ProtocolParser::string_to_command(const std::string& cmd) {
    std::string upper = cmd;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    
    static const std::unordered_map<std::string, ProtocolCommand> cmd_map = {
        {"PING", ProtocolCommand::PING},
        {"SET", ProtocolCommand::SET},
        {"GET", ProtocolCommand::GET},
        {"DEL", ProtocolCommand::DEL},
        {"EXISTS", ProtocolCommand::EXISTS},
        {"MSET", ProtocolCommand::MSET},
        {"MGET", ProtocolCommand::MGET},
        {"EXPIRE", ProtocolCommand::EXPIRE},
        {"TTL", ProtocolCommand::TTL},
        {"PERSIST", ProtocolCommand::PERSIST},
        {"KEYS", ProtocolCommand::KEYS},
        {"DBSIZE", ProtocolCommand::DBSIZE},
        {"FLUSHDB", ProtocolCommand::FLUSHDB},
        {"FLUSHALL", ProtocolCommand::FLUSHALL},
        {"INFO", ProtocolCommand::INFO},
        {"AUTH", ProtocolCommand::AUTH},
        {"LOGIN", ProtocolCommand::LOGIN},
        {"LOGOUT", ProtocolCommand::LOGOUT},
        {"WHOAMI", ProtocolCommand::WHOAMI},
        {"CLUSTER", ProtocolCommand::CLUSTER_INFO},
        {"CLUSTER_INFO", ProtocolCommand::CLUSTER_INFO},
        {"CLUSTER_NODES", ProtocolCommand::CLUSTER_NODES},
        {"CLUSTER_MEET", ProtocolCommand::CLUSTER_MEET},
        {"CLUSTER_FORGET", ProtocolCommand::CLUSTER_FORGET},
        {"CLUSTER_REPLICATE", ProtocolCommand::CLUSTER_REPLICATE},
        {"SAVE", ProtocolCommand::SAVE},
        {"BGSAVE", ProtocolCommand::BGSAVE},
        {"LASTSAVE", ProtocolCommand::LASTSAVE},
        {"BGREWRITEAOF", ProtocolCommand::BGREWRITEAOF},
        {"CONFIG", ProtocolCommand::CONFIG_GET},
        {"CONFIG_GET", ProtocolCommand::CONFIG_GET},
        {"CONFIG_SET", ProtocolCommand::CONFIG_SET},
        {"CONFIG_REWRITE", ProtocolCommand::CONFIG_REWRITE},
        {"MONITOR", ProtocolCommand::MONITOR},
        {"CLIENT", ProtocolCommand::CLIENT_LIST},
        {"CLIENT_LIST", ProtocolCommand::CLIENT_LIST},
        {"CLIENT_KILL", ProtocolCommand::CLIENT_KILL},
        {"SYNC", ProtocolCommand::SYNC},
        {"PSYNC", ProtocolCommand::PSYNC},
        {"QUIT", ProtocolCommand::QUIT},
        {"SHUTDOWN", ProtocolCommand::SHUTDOWN},
        {"TIME", ProtocolCommand::TIME},
        {"ECHO", ProtocolCommand::ECHO},
        {"SELECT", ProtocolCommand::SELECT},
        {"SLOWLOG", ProtocolCommand::UNKNOWN}
    };
    
    auto it = cmd_map.find(upper);
    return it != cmd_map.end() ? it->second : ProtocolCommand::UNKNOWN;
}

std::string ProtocolParser::command_to_string(ProtocolCommand cmd) {
    switch (cmd) {
        case ProtocolCommand::PING: return "PING";
        case ProtocolCommand::SET: return "SET";
        case ProtocolCommand::GET: return "GET";
        case ProtocolCommand::DEL: return "DEL";
        case ProtocolCommand::EXISTS: return "EXISTS";
        case ProtocolCommand::MSET: return "MSET";
        case ProtocolCommand::MGET: return "MGET";
        case ProtocolCommand::EXPIRE: return "EXPIRE";
        case ProtocolCommand::TTL: return "TTL";
        case ProtocolCommand::PERSIST: return "PERSIST";
        case ProtocolCommand::KEYS: return "KEYS";
        case ProtocolCommand::DBSIZE: return "DBSIZE";
        case ProtocolCommand::FLUSHDB: return "FLUSHDB";
        case ProtocolCommand::FLUSHALL: return "FLUSHALL";
        case ProtocolCommand::INFO: return "INFO";
        case ProtocolCommand::AUTH: return "AUTH";
        case ProtocolCommand::LOGIN: return "LOGIN";
        case ProtocolCommand::LOGOUT: return "LOGOUT";
        case ProtocolCommand::WHOAMI: return "WHOAMI";
        case ProtocolCommand::CLUSTER_INFO: return "CLUSTER_INFO";
        case ProtocolCommand::CLUSTER_NODES: return "CLUSTER_NODES";
        case ProtocolCommand::CLUSTER_MEET: return "CLUSTER_MEET";
        case ProtocolCommand::CLUSTER_FORGET: return "CLUSTER_FORGET";
        case ProtocolCommand::CLUSTER_REPLICATE: return "CLUSTER_REPLICATE";
        case ProtocolCommand::SAVE: return "SAVE";
        case ProtocolCommand::BGSAVE: return "BGSAVE";
        case ProtocolCommand::LASTSAVE: return "LASTSAVE";
        case ProtocolCommand::BGREWRITEAOF: return "BGREWRITEAOF";
        case ProtocolCommand::CONFIG_GET: return "CONFIG_GET";
        case ProtocolCommand::CONFIG_SET: return "CONFIG_SET";
        case ProtocolCommand::CONFIG_REWRITE: return "CONFIG_REWRITE";
        case ProtocolCommand::MONITOR: return "MONITOR";
        case ProtocolCommand::CLIENT_LIST: return "CLIENT_LIST";
        case ProtocolCommand::CLIENT_KILL: return "CLIENT_KILL";
        case ProtocolCommand::SYNC: return "SYNC";
        case ProtocolCommand::PSYNC: return "PSYNC";
        case ProtocolCommand::QUIT: return "QUIT";
        case ProtocolCommand::SHUTDOWN: return "SHUTDOWN";
        case ProtocolCommand::TIME: return "TIME";
        case ProtocolCommand::ECHO: return "ECHO";
        case ProtocolCommand::SELECT: return "SELECT";
        default: return "UNKNOWN";
    }
}

// ==================== TCPServer 实现 ====================

TCPServer::TCPServer(const std::string& host, uint16_t port, size_t max_connections)
    : server_socket_(INVALID_SOCKET_VALUE),
      host_(host),
      port_(port),
      running_(false),
      max_connections_(max_connections),
      total_connections_(0),
      rejected_connections_(0) {
}

TCPServer::~TCPServer() {
    stop();
}

bool TCPServer::init_winsock() {
#ifdef _WIN32
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        LOG_ERROR("WSAStartup failed: " + std::to_string(result));
        return false;
    }
    return true;
#else
    return true;
#endif
}

void TCPServer::cleanup_winsock() {
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TCPServer::start() {
    if (running_) return true;
    
    if (!init_winsock()) {
        return false;
    }
    
    server_socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket_ == INVALID_SOCKET_VALUE) {
        LOG_ERROR("Failed to create socket");
        cleanup_winsock();
        return false;
    }
    
    int opt = 1;
    setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, 
               reinterpret_cast<const char*>(&opt), sizeof(opt));
    
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port_);
    
    if (host_ == "0.0.0.0" || host_.empty()) {
        server_addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, host_.c_str(), &server_addr.sin_addr);
    }
    
    if (bind(server_socket_, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) != 0) {
        LOG_ERROR("Failed to bind socket to port " + std::to_string(port_));
#ifdef _WIN32
        closesocket(server_socket_);
#else
        close(server_socket_);
#endif
        cleanup_winsock();
        return false;
    }
    
    if (listen(server_socket_, SOMAXCONN) != 0) {
        LOG_ERROR("Failed to listen on socket");
#ifdef _WIN32
        closesocket(server_socket_);
#else
        close(server_socket_);
#endif
        cleanup_winsock();
        return false;
    }
    
    running_ = true;
    accept_thread_ = std::make_unique<std::thread>(&TCPServer::accept_loop, this);
    
    LOG_INFO("Server started on " + host_ + ":" + std::to_string(port_));
    return true;
}

void TCPServer::stop() {
    if (!running_) return;
    
    running_ = false;
    
#ifdef _WIN32
    shutdown(server_socket_, SD_BOTH);
    closesocket(server_socket_);
#else
    shutdown(server_socket_, SHUT_RDWR);
    close(server_socket_);
#endif
    
    if (accept_thread_ && accept_thread_->joinable()) {
        accept_thread_->join();
    }
    
    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex_);
        for (auto& pair : clients_) {
            auto& client = pair.second;
            if (client->socket != INVALID_SOCKET_VALUE) {
#ifdef _WIN32
                closesocket(client->socket);
#else
                close(client->socket);
#endif
            }
        }
        clients_.clear();
    }
    
    cleanup_winsock();
    
    LOG_INFO("Server stopped");
}

void TCPServer::accept_loop() {
    while (running_) {
        sockaddr_in client_addr{};
        socklen_t addr_len = sizeof(client_addr);
        
        SocketType client_socket = accept(server_socket_, 
                                            reinterpret_cast<sockaddr*>(&client_addr), 
                                            &addr_len);
        
        if (client_socket == INVALID_SOCKET_VALUE) {
            if (!running_) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        
        if (get_current_connections() >= max_connections_) {
            LOG_WARNING("Max connections reached, rejecting new connection");
            rejected_connections_++;
#ifdef _WIN32
            closesocket(client_socket);
#else
            close(client_socket);
#endif
            continue;
        }
        
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        
        auto client = std::make_shared<ClientConnection>();
        client->socket = client_socket;
        client->client_id = generate_unique_id();
        client->host = client_ip;
        client->port = ntohs(client_addr.sin_port);
        
        add_client(client);
        total_connections_++;
        
        LOG_INFO("New connection from " + std::string(client_ip) + ":" + 
                 std::to_string(client->port));
    }
}

void TCPServer::add_client(const std::shared_ptr<ClientConnection>& client) {
    std::unique_lock<std::shared_mutex> lock(clients_mutex_);
    clients_[client->client_id] = client;
}

void TCPServer::remove_client(const std::string& client_id) {
    std::unique_lock<std::shared_mutex> lock(clients_mutex_);
    
    auto it = clients_.find(client_id);
    if (it != clients_.end()) {
        auto& client = it->second;
        if (client->socket != INVALID_SOCKET_VALUE) {
#ifdef _WIN32
            closesocket(client->socket);
#else
            close(client->socket);
#endif
        }
        clients_.erase(it);
        
        LOG_INFO("Client disconnected: " + client->host + ":" + std::to_string(client->port));
    }
}

std::shared_ptr<ClientConnection> TCPServer::get_client(const std::string& client_id) {
    std::shared_lock<std::shared_mutex> lock(clients_mutex_);
    
    auto it = clients_.find(client_id);
    if (it != clients_.end()) {
        return it->second;
    }
    return nullptr;
}

size_t TCPServer::get_current_connections() const {
    std::shared_lock<std::shared_mutex> lock(clients_mutex_);
    return clients_.size();
}

std::string TCPServer::get_stats() const {
    std::stringstream ss;
    ss << "TCP Server Stats:" << std::endl;
    ss << "  Address: " << host_ << ":" << port_ << std::endl;
    ss << "  Current Connections: " << get_current_connections() << std::endl;
    ss << "  Total Connections: " << total_connections_ << std::endl;
    ss << "  Rejected Connections: " << rejected_connections_ << std::endl;
    ss << "  Max Connections: " << max_connections_ << std::endl;
    return ss.str();
}

// ==================== TCPClient 实现 ====================

TCPClient::TCPClient()
    : socket_(INVALID_SOCKET_VALUE),
      port_(0) {
}

TCPClient::~TCPClient() {
    disconnect();
}

bool TCPClient::init_winsock() {
#ifdef _WIN32
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    return result == 0;
#else
    return true;
#endif
}

void TCPClient::cleanup_winsock() {
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TCPClient::connect(const std::string& host, uint16_t port, int timeout_ms) {
    if (is_connected()) {
        disconnect();
    }
    
    if (!init_winsock()) {
        return false;
    }
    
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_ == INVALID_SOCKET_VALUE) {
        LOG_ERROR("Failed to create client socket");
        cleanup_winsock();
        return false;
    }
    
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr) <= 0) {
        LOG_ERROR("Invalid address: " + host);
#ifdef _WIN32
        closesocket(socket_);
#else
        close(socket_);
#endif
        socket_ = INVALID_SOCKET_VALUE;
        cleanup_winsock();
        return false;
    }
    
    if (::connect(socket_, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) != 0) {
        LOG_ERROR("Failed to connect to " + host + ":" + std::to_string(port));
#ifdef _WIN32
        closesocket(socket_);
#else
        close(socket_);
#endif
        socket_ = INVALID_SOCKET_VALUE;
        cleanup_winsock();
        return false;
    }
    
    host_ = host;
    port_ = port;
    
    LOG_INFO("Connected to " + host + ":" + std::to_string(port));
    return true;
}

void TCPClient::disconnect() {
    if (!is_connected()) return;
    
#ifdef _WIN32
    shutdown(socket_, SD_BOTH);
    closesocket(socket_);
#else
    shutdown(socket_, SHUT_RDWR);
    close(socket_);
#endif
    
    socket_ = INVALID_SOCKET_VALUE;
    read_buffer_.clear();
    cleanup_winsock();
    
    LOG_INFO("Disconnected from " + host_ + ":" + std::to_string(port_));
}

bool TCPClient::is_connected() const {
    return socket_ != INVALID_SOCKET_VALUE;
}

ssize_t TCPClient::send(const std::string& data) {
    if (!is_connected()) return -1;
    
    ssize_t total_sent = 0;
    const char* ptr = data.data();
    size_t remaining = data.size();
    
    while (remaining > 0) {
        ssize_t sent = ::send(socket_, ptr + total_sent, 
                               static_cast<int>(remaining), 0);
        if (sent <= 0) {
            return -1;
        }
        total_sent += sent;
        remaining -= sent;
    }
    
    return total_sent;
}

ssize_t TCPClient::receive(char* buffer, size_t size) {
    if (!is_connected()) return -1;
    
    ssize_t received = ::recv(socket_, buffer, static_cast<int>(size), 0);
    return received;
}

ProtocolResponse TCPClient::execute_command(const std::string& command,
                                              const std::vector<std::string>& args) {
    std::string request = ProtocolParser::format_aof_command(command, args);
    
    if (send(request) < 0) {
        return ProtocolResponse::error("Failed to send command");
    }
    
    char buffer[4096];
    std::string response_data;
    
    ssize_t received = receive(buffer, sizeof(buffer));
    if (received <= 0) {
        return ProtocolResponse::error("Failed to receive response");
    }
    
    response_data = std::string(buffer, received);
    
    if (!response_data.empty() && response_data[0] == '+') {
        size_t end = response_data.find("\r\n");
        if (end != std::string::npos) {
            return ProtocolResponse::simple_string(response_data.substr(1, end - 1));
        }
    } else if (!response_data.empty() && response_data[0] == '-') {
        size_t end = response_data.find("\r\n");
        if (end != std::string::npos) {
            return ProtocolResponse::error(response_data.substr(1, end - 1));
        }
    } else if (!response_data.empty() && response_data[0] == ':') {
        size_t end = response_data.find("\r\n");
        if (end != std::string::npos) {
            try {
                return ProtocolResponse::integer(std::stoll(response_data.substr(1, end - 1)));
            } catch (...) {
                return ProtocolResponse::integer(0);
            }
        }
    } else if (!response_data.empty() && response_data[0] == '$') {
        size_t end = response_data.find("\r\n");
        if (end != std::string::npos) {
            std::string len_str = response_data.substr(1, end - 1);
            if (len_str == "-1") {
                return ProtocolResponse::null_bulk_string();
            }
            try {
                size_t len = std::stoull(len_str);
                if (end + 2 + len < response_data.size()) {
                    return ProtocolResponse::bulk_string(response_data.substr(end + 2, len));
                }
            } catch (...) {}
        }
    }
    
    return ProtocolResponse::simple_string(response_data);
}
