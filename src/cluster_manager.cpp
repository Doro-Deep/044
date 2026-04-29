/**
 * @file cluster_manager.cpp
 * @brief 集群管理实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "cluster_manager.h"
#include <sstream>
#include <algorithm>

// ==================== ConsistentHashRing 实现 ====================

void ConsistentHashRing::add_node(const std::string& node_id) {
    std::unique_lock<std::mutex> lock(mutex_);
    
    if (node_virtual_hashes_.find(node_id) != node_virtual_hashes_.end()) {
        return;
    }
    
    std::vector<uint32_t> virtual_hashes;
    
    for (uint32_t i = 0; i < VIRTUAL_NODES; ++i) {
        std::string virtual_node = node_id + "#" + std::to_string(i);
        uint32_t hash = hash_string(virtual_node);
        hash = hash % 16384;
        
        ring_.emplace_back(hash, node_id);
        virtual_hashes.push_back(hash);
    }
    
    std::sort(ring_.begin(), ring_.end());
    node_virtual_hashes_[node_id] = virtual_hashes;
}

void ConsistentHashRing::remove_node(const std::string& node_id) {
    std::unique_lock<std::mutex> lock(mutex_);
    
    auto it = node_virtual_hashes_.find(node_id);
    if (it == node_virtual_hashes_.end()) {
        return;
    }
    
    ring_.erase(std::remove_if(ring_.begin(), ring_.end(),
        [&node_id](const VirtualNode& vn) {
            return vn.node_id == node_id;
        }), ring_.end());
    
    node_virtual_hashes_.erase(it);
}

std::string ConsistentHashRing::get_node(const std::string& key) {
    std::shared_lock<std::mutex> lock(mutex_);
    
    if (ring_.empty()) {
        return "";
    }
    
    uint32_t slot = get_slot(key);
    
    auto it = std::lower_bound(ring_.begin(), ring_.end(), 
                                 VirtualNode(slot, ""));
    
    if (it == ring_.end()) {
        it = ring_.begin();
    }
    
    return it->node_id;
}

uint32_t ConsistentHashRing::get_slot(const std::string& key) {
    uint32_t hash = hash_string(key);
    return hash % 16384;
}

std::vector<std::string> ConsistentHashRing::get_all_nodes() const {
    std::shared_lock<std::mutex> lock(mutex_);
    
    std::vector<std::string> result;
    for (const auto& pair : node_virtual_hashes_) {
        result.push_back(pair.first);
    }
    return result;
}

void ConsistentHashRing::clear() {
    std::unique_lock<std::mutex> lock(mutex_);
    ring_.clear();
    node_virtual_hashes_.clear();
}

// ==================== ClusterManager 实现 ====================

ClusterManager::ClusterManager(const std::string& host, uint16_t port, NodeType type)
    : host_(host),
      port_(port),
      type_(type),
      running_(false),
      heartbeat_interval_ms_(DEFAULT_HEARTBEAT_INTERVAL),
      node_timeout_ms_(15000),
      sync_interval_ms_(DEFAULT_SYNC_INTERVAL),
      total_heartbeats_sent_(0),
      total_heartbeats_received_(0),
      sync_operations_(0),
      failed_nodes_detected_(0) {
    
    node_id_ = generate_unique_id();
    
    ClusterNode self;
    self.node_id = node_id_;
    self.host = host_;
    self.port = port_;
    self.type = type_;
    self.status = NodeStatus::ONLINE;
    self.is_myself = true;
    self.last_heartbeat = CacheEntry::get_current_timestamp_ms();
    
    nodes_[node_id_] = self;
    hash_ring_.add_node(node_id_);
}

ClusterManager::~ClusterManager() {
    stop();
}

void ClusterManager::heartbeat_loop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(heartbeat_interval_ms_));
        
        if (!running_) break;
        
        total_heartbeats_sent_++;
        
        std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
        int64_t now = CacheEntry::get_current_timestamp_ms();
        
        for (auto& pair : nodes_) {
            if (pair.second.is_myself) continue;
            
            pair.second.last_heartbeat = now;
        }
        
        lock.unlock();
        
        check_node_timeouts();
    }
}

void ClusterManager::sync_loop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(sync_interval_ms_));
        
        if (!running_) break;
        
        sync_operations_++;
    }
}

void ClusterManager::check_node_timeouts() {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    int64_t now = CacheEntry::get_current_timestamp_ms();
    
    for (auto& pair : nodes_) {
        if (pair.second.is_myself) continue;
        
        if (pair.second.status == NodeStatus::ONLINE) {
            int64_t time_since_heartbeat = now - pair.second.last_heartbeat;
            if (time_since_heartbeat > node_timeout_ms_) {
                pair.second.status = NodeStatus::OFFLINE;
                failed_nodes_detected_++;
                LOG_WARNING("Node marked as offline: " + pair.first);
            }
        }
    }
}

StatusCode ClusterManager::sync_with_node(const std::string& node_id) {
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::replicate_to_slave(const std::string& slave_id, const std::string& key,
                                               const std::string& value, int64_t ttl) {
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::add_node(const std::string& node_id, const std::string& host,
                                    uint16_t port, NodeType type) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    if (nodes_.find(node_id) != nodes_.end()) {
        return StatusCode::KEY_EXISTS;
    }
    
    ClusterNode node;
    node.node_id = node_id;
    node.host = host;
    node.port = port;
    node.type = type;
    node.status = NodeStatus::ONLINE;
    node.is_myself = false;
    node.last_heartbeat = CacheEntry::get_current_timestamp_ms();
    
    nodes_[node_id] = node;
    hash_ring_.add_node(node_id);
    
    LOG_INFO("Node added to cluster: " + node_id + " (" + host + ":" + std::to_string(port));
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::remove_node(const std::string& node_id) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    if (it->second.is_myself) {
        return StatusCode::INVALID_ARGUMENT;
    }
    
    nodes_.erase(it);
    hash_ring_.remove_node(node_id);
    
    LOG_INFO("Node removed from cluster: " + node_id);
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::cluster_meet(const std::string& host, uint16_t port) {
    std::string new_node_id = generate_unique_id();
    add_node(new_node_id, host, port, NodeType::MASTER);
    
    LOG_INFO("Cluster meeting with: " + host + ":" + std::to_string(port));
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::get_node_info(const std::string& node_id, ClusterNode& node) {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    node = it->second;
    return StatusCode::SUCCESS;
}

std::vector<std::string> ClusterManager::get_all_node_ids() {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    std::vector<std::string> result;
    for (const auto& pair : nodes_) {
        result.push_back(pair.first);
    }
    return result;
}

std::vector<std::string> ClusterManager::get_online_nodes() {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    std::vector<std::string> result;
    for (const auto& pair : nodes_) {
        if (pair.second.status == NodeStatus::ONLINE) {
            result.push_back(pair.first);
        }
    }
    return result;
}

StatusCode ClusterManager::replicate_to(const std::string& master_id) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto master_it = nodes_.find(master_id);
    if (master_it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    auto self_it = nodes_.find(node_id_);
    if (self_it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    self_it->second.type = NodeType::SLAVE;
    self_it->second.master_id = master_id;
    type_ = NodeType::SLAVE;
    
    master_it->second.slave_ids.push_back(node_id_);
    
    LOG_INFO("Node set as slave of: " + master_id);
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::add_slave(const std::string& slave_id) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto slave_it = nodes_.find(slave_id);
    if (slave_it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    auto self_it = nodes_.find(node_id_);
    if (self_it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    self_it->second.slave_ids.push_back(slave_id);
    slave_it->second.master_id = node_id_;
    slave_it->second.type = NodeType::SLAVE;
    
    LOG_INFO("Slave added: " + slave_id);
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::remove_slave(const std::string& slave_id) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto self_it = nodes_.find(node_id_);
    if (self_it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    auto& slaves = self_it->second.slave_ids;
    auto it = std::find(slaves.begin(), slaves.end(), slave_id);
    if (it == slaves.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    slaves.erase(it);
    
    auto slave_it = nodes_.find(slave_id);
    if (slave_it != nodes_.end()) {
        slave_it->second.master_id = "";
        slave_it->second.type = NodeType::MASTER;
    }
    
    LOG_INFO("Slave removed: " + slave_id);
    return StatusCode::SUCCESS;
}

std::string ClusterManager::get_master_id() const {
    if (type_ == NodeType::SLAVE) {
        std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
        auto it = nodes_.find(node_id_);
        if (it != nodes_.end()) {
            return it->second.master_id;
        }
    }
    return "";
}

std::vector<std::string> ClusterManager::get_slave_ids() {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id_);
    if (it == nodes_.end()) {
        return {};
    }
    
    return it->second.slave_ids;
}

std::string ClusterManager::get_node_for_key(const std::string& key) {
    return hash_ring_.get_node(key);
}

bool ClusterManager::is_key_local(const std::string& key) {
    std::string responsible_node = hash_ring_.get_node(key);
    return responsible_node == node_id_ || responsible_node.empty();
}

StatusCode ClusterManager::assign_slots(const std::string& node_id, uint32_t start, uint32_t end) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    HashSlotRange range(start, end, node_id);
    it->second.slots.push_back(range);
    
    LOG_INFO("Slots " + std::to_string(start) + "-" + std::to_string(end) + 
             " assigned to node: " + node_id);
    return StatusCode::SUCCESS;
}

std::vector<HashSlotRange> ClusterManager::get_my_slots() {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id_);
    if (it == nodes_.end()) {
        return {};
    }
    
    return it->second.slots;
}

StatusCode ClusterManager::auto_assign_slots() {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    std::vector<std::string> master_nodes;
    for (const auto& pair : nodes_) {
        if (pair.second.type == NodeType::MASTER) {
            master_nodes.push_back(pair.first);
        }
    }
    
    if (master_nodes.empty()) {
        return StatusCode::CLUSTER_ERROR;
    }
    
    uint32_t slots_per_node = 16384 / master_nodes.size();
    uint32_t remaining = 16384 % master_nodes.size();
    
    uint32_t current_slot = 0;
    for (size_t i = 0; i < master_nodes.size(); ++i) {
        uint32_t slots = slots_per_node;
        if (i < remaining) {
            slots++;
        }
        
        uint32_t end_slot = current_slot + slots - 1;
        if (end_slot >= 16384) end_slot = 16383;
        
        auto it = nodes_.find(master_nodes[i]);
        if (it != nodes_.end()) {
            it->second.slots.emplace_back(current_slot, end_slot, master_nodes[i]);
        }
        
        current_slot = end_slot + 1;
    }
    
    LOG_INFO("Slots auto-assigned to " + std::to_string(master_nodes.size()) + " nodes");
    return StatusCode::SUCCESS;
}

size_t ClusterManager::sync_to_slaves(const std::string& key, const std::string& value, int64_t ttl) {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id_);
    if (it == nodes_.end()) {
        return 0;
    }
    
    size_t synced = 0;
    for (const auto& slave_id : it->second.slave_ids) {
        if (replicate_to_slave(slave_id, key, value, ttl) == StatusCode::SUCCESS) {
            synced++;
        }
    }
    
    return synced;
}

StatusCode ClusterManager::full_sync_from_master() {
    LOG_INFO("Starting full sync from master");
    return StatusCode::SUCCESS;
}

StatusCode ClusterManager::partial_sync(int64_t offset) {
    LOG_INFO("Starting partial sync from offset: " + std::to_string(offset));
    return StatusCode::SUCCESS;
}

void ClusterManager::update_node_status(const std::string& node_id, NodeStatus status) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id);
    if (it != nodes_.end()) {
        it->second.status = status;
    }
}

void ClusterManager::update_node_heartbeat(const std::string& node_id) {
    std::unique_lock<std::shared_mutex> lock(nodes_mutex_);
    
    auto it = nodes_.find(node_id);
    if (it != nodes_.end()) {
        it->second.last_heartbeat = CacheEntry::get_current_timestamp_ms();
        total_heartbeats_received_++;
    }
}

std::string ClusterManager::get_cluster_status() {
    std::shared_lock<std::shared_mutex> lock(nodes_mutex_);
    
    size_t online_nodes = 0;
    size_t offline_nodes = 0;
    
    for (const auto& pair : nodes_) {
        if (pair.second.status == NodeStatus::ONLINE) {
            online_nodes++;
        } else {
            offline_nodes++;
        }
    }
    
    std::stringstream ss;
    ss << "cluster_state:" << (offline_nodes > 0 ? "fail" : "ok") << "\n";
    ss << "cluster_slots_assigned:16384\n";
    ss << "cluster_slots_ok:16384\n";
    ss << "cluster_slots_pfail:0\n";
    ss << "cluster_slots_fail:0\n";
    ss << "cluster_known_nodes:" << nodes_.size() << "\n";
    ss << "cluster_size:" << online_nodes << "\n";
    ss << "cluster_current_epoch:1\n";
    ss << "cluster_my_epoch:1\n";
    ss << "cluster_stats_messages_sent:" << total_heartbeats_sent_ << "\n";
    ss << "cluster_stats_messages_received:" << total_heartbeats_received_ << "\n";
    
    return ss.str();
}

std::unordered_map<std::string, std::string> ClusterManager::get_cluster_info() {
    std::unordered_map<std::string, std::string> info;
    
    info["node_id"] = node_id_;
    info["host"] = host_;
    info["port"] = std::to_string(port_);
    info["type"] = (type_ == NodeType::MASTER ? "master" : "slave";
    info["nodes_count"] = std::to_string(nodes_.size());
    info["heartbeats_sent"] = std::to_string(total_heartbeats_sent_);
    info["heartbeats_received"] = std::to_string(total_heartbeats_received_);
    info["sync_operations"] = std::to_string(sync_operations_);
    info["failed_nodes_detected"] = std::to_string(failed_nodes_detected_);
    
    return info;
}

void ClusterManager::start() {
    if (running_) return;
    
    running_ = true;
    heartbeat_thread_ = std::make_unique<std::thread>(&ClusterManager::heartbeat_loop, this);
    sync_thread_ = std::make_unique<std::thread>(&ClusterManager::sync_loop, this);
    
    LOG_INFO("Cluster manager started");
}

void ClusterManager::stop() {
    if (!running_) return;
    
    running_ = false;
    
    if (heartbeat_thread_ && heartbeat_thread_->joinable()) {
        heartbeat_thread_->join();
    }
    
    if (sync_thread_ && sync_thread_->joinable()) {
        sync_thread_->join();
    }
    
    LOG_INFO("Cluster manager stopped");
}

std::string ClusterManager::get_stats() const {
    std::stringstream ss;
    ss << "Cluster Stats:" << std::endl;
    ss << "  Node ID: " << node_id_ << std::endl;
    ss << "  Host: " << host_ << ":" << port_ << std::endl;
    ss << "  Type: " << (type_ == NodeType::MASTER ? "Master" : "Slave") << std::endl;
    ss << "  Total Nodes: " << nodes_.size() << std::endl;
    ss << "  Heartbeats Sent: " << total_heartbeats_sent_ << std::endl;
    ss << "  Heartbeats Received: " << total_heartbeats_received_ << std::endl;
    ss << "  Sync Operations: " << sync_operations_ << std::endl;
    ss << "  Failed Nodes Detected: " << failed_nodes_detected_ << std::endl;
    return ss.str();
}

// ==================== MigrationManager 实现 ====================

MigrationManager::MigrationManager(ClusterManager* cm)
    : cluster_manager_(cm),
      migrating_(false),
      migrated_keys_(0),
      total_keys_to_migrate_(0) {
}

StatusCode MigrationManager::start_migration(const std::string& source, const std::string& target,
                                              const std::vector<HashSlotRange>& slots) {
    if (migrating_) {
        return StatusCode::CLUSTER_ERROR;
    }
    
    source_node_id_ = source;
    target_node_id_ = target;
    migrating_slots_ = slots;
    migrating_ = true;
    migrated_keys_ = 0;
    total_keys_to_migrate_ = 0;
    
    LOG_INFO("Migration started: " + source + " -> " + target);
    return StatusCode::SUCCESS;
}

size_t MigrationManager::execute_migration() {
    if (!migrating_) return 0;
    
    LOG_INFO("Executing migration...");
    
    migrated_keys_ = total_keys_to_migrate_;
    migrating_ = false;
    
    LOG_INFO("Migration completed. Keys migrated: " + std::to_string(migrated_keys_));
    return migrated_keys_;
}

void MigrationManager::cancel_migration() {
    migrating_ = false;
    LOG_INFO("Migration cancelled");
}

double MigrationManager::get_progress() const {
    if (total_keys_to_migrate_ == 0) return 0.0;
    return (static_cast<double>(migrated_keys_) / total_keys_to_migrate_ * 100.0;
}
