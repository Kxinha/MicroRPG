// Authoritative LAN Multiplayer (port of net.gd) over non-blocking POSIX TCP sockets.
// Zero external dependencies, no Raylib here.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "entities.h"

struct World;

constexpr const char* MRPG_VERSION = "7.0.0";
constexpr uint16_t NET_DEFAULT_PORT = 7777;
constexpr float NET_SYNC_INTERVAL = 0.05f; // 20 Hz

struct NetPeer {
    int fd = -1;
    int pid = 0;
    bool greeted = false;
    std::string name;
    std::string cls = "Warrior";
    std::vector<uint8_t> rx;
    std::vector<uint8_t> tx;
    Input last_in{};
};

struct NetSession {
    bool is_host = false;
    bool running = false;
    bool connected = false;
    std::string version = MRPG_VERSION;
    std::string local_name = "Hero";
    std::string local_cls = "Warrior";
    std::string status;
    std::string error;

    int listen_fd = -1;
    int next_pid = 2;
    uint16_t port = 0;
    std::vector<NetPeer> peers; // host: connected guests
    NetPeer server{};           // guest: link to host
    float sync_acc = 0.0f;
    int snapshots_rx = 0;

    ~NetSession() { close(); }

    bool host(uint16_t listen_port = NET_DEFAULT_PORT);
    bool join(const std::string& ip, uint16_t target_port = NET_DEFAULT_PORT);
    void close();

    // Non-blocking network pump: accepts/reads/writes packets, syncs World snapshots.
    void poll(float dt, World& w, const Input& local_in);

    int guest_count() const;
};
