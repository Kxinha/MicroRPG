// Authoritative LAN Multiplayer over non-blocking POSIX TCP sockets.
#include "net.h"
#include "json.h"
#include "save.h"
#include "world.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstring>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
void wsa_init() {
#ifdef _WIN32
    static bool done = false;
    if (!done) { WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); done = true; }
#endif
}

void close_sock(int fd) {
    if (fd < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)fd);
#else
    ::close(fd);
#endif
}

bool sock_would_block() {
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
#endif
}

void set_nonblock(int fd) {
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket((SOCKET)fd, FIONBIO, &nb);
#else
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
#endif
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
}

void queue_msg(NetPeer& p, const std::string& payload) {
    uint32_t len = (uint32_t)payload.size();
    uint8_t hdr[4] = {
        (uint8_t)((len >> 24) & 0xFF),
        (uint8_t)((len >> 16) & 0xFF),
        (uint8_t)((len >> 8) & 0xFF),
        (uint8_t)(len & 0xFF),
    };
    p.tx.insert(p.tx.end(), hdr, hdr + 4);
    p.tx.insert(p.tx.end(), payload.begin(), payload.end());
}

bool flush_tx(NetPeer& p) {
    if (p.fd < 0 || p.tx.empty()) return true;
    while (!p.tx.empty()) {
        auto n = send(p.fd, reinterpret_cast<const char*>(p.tx.data()), (int)p.tx.size(), MSG_NOSIGNAL);
        if (n > 0) p.tx.erase(p.tx.begin(), p.tx.begin() + (ptrdiff_t)n);
        else if (n < 0 && sock_would_block()) break;
        else return false;
    }
    return true;
}

bool pump_rx(NetPeer& p) {
    if (p.fd < 0) return false;
    uint8_t buf[4096];
    for (;;) {
        auto n = recv(p.fd, reinterpret_cast<char*>(buf), (int)sizeof(buf), 0);
        if (n > 0) p.rx.insert(p.rx.end(), buf, buf + n);
        else if (n == 0) return false;
        else if (sock_would_block()) break;
        else return false;
    }
    return true;
}

int64_t steady_now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void send_rtt_probe(NetPeer& p, int64_t now) {
    if (p.rtt_sent_ms > 0 && now - p.rtt_sent_ms < 3000) return; // wait for in-flight probe (3s timeout)
    p.rtt_seq++;
    p.rtt_sent_ms = now;
    queue_msg(p, "RTT " + std::to_string(p.rtt_seq));
}

void handle_rtt_ack(NetPeer& p, const std::string& tail, int64_t now) {
    if (p.rtt_sent_ms <= 0) return;
    uint32_t seq = (uint32_t)std::strtoul(tail.c_str(), nullptr, 10);
    if (seq != p.rtt_seq) return;
    p.rtt_ms = (int)std::clamp<int64_t>(now - p.rtt_sent_ms, 0, 9999);
    p.rtt_sent_ms = 0;
}

bool pop_msg(NetPeer& p, std::string& out) {
    if (p.rx.size() < 4) return false;
    uint32_t len = ((uint32_t)p.rx[0] << 24) | ((uint32_t)p.rx[1] << 16) | ((uint32_t)p.rx[2] << 8) | (uint32_t)p.rx[3];
    if (len > 4u * 1024u * 1024u) { p.rx.clear(); return false; }
    if (p.rx.size() < 4u + len) return false;
    out.assign(reinterpret_cast<const char*>(p.rx.data() + 4), len);
    p.rx.erase(p.rx.begin(), p.rx.begin() + (ptrdiff_t)(4u + len));
    return true;
}
} // namespace

void NetSession::close() {
    if (listen_fd >= 0) { close_sock(listen_fd); listen_fd = -1; }
    for (NetPeer& p : peers) if (p.fd >= 0) close_sock(p.fd);
    peers.clear();
    if (server.fd >= 0) { close_sock(server.fd); server.fd = -1; }
    server = NetPeer{};
    running = false;
    connected = false;
    is_host = false;
    port = 0;
    sync_acc = 0.0f;
    rtt_acc = 0.0f;
}

bool NetSession::host(uint16_t listen_port) {
    close();
    wsa_init();
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { error = "Could not create socket"; return false; }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(listen_port);
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close_sock(fd);
        error = "Port already in use";
        return false;
    }
    if (listen(fd, 8) < 0) {
        close_sock(fd);
        error = "Listen failed";
        return false;
    }
    socklen_t alen = sizeof(addr);
    if (getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &alen) == 0)
        port = ntohs(addr.sin_port);
    set_nonblock(fd);
    listen_fd = fd;
    is_host = true;
    running = true;
    connected = true;
    error.clear();
    status = "Hosting on port " + std::to_string(port);
    return true;
}

bool NetSession::join(const std::string& ip, uint16_t target_port) {
    close();
    wsa_init();
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { error = "Could not create socket"; return false; }
    set_nonblock(fd);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(target_port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) { // a name ("mypc.local"): ask the resolver
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(ip.c_str(), nullptr, &hints, &res) != 0 || !res) {
            close_sock(fd);
            error = "Could not find " + ip;
            return false;
        }
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }
    int r = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (r < 0 && !sock_would_block()) {
        close_sock(fd);
        error = "Could not connect to host";
        return false;
    }
    server = NetPeer{};
    server.fd = fd;
    queue_msg(server, "MICRORPG " + version);
    is_host = false;
    running = true;
    connected = false;
    port = target_port;
    snapshots_rx = 0;
    error.clear();
    status = "Connecting to " + ip + ":" + std::to_string(target_port);
    return true;
}

bool net_shout_ok(const std::string& msg) {
    return msg == "Follow me" || msg == "Need healing" || msg == "Boss here";
}

void NetSession::send_ping(World& w, float x, float y, const std::string& k) {
    if (!running || is_host) { w.add_ping(1, x, y, k); return; } // solo marks work too, like Godot's offline peer
    if (!connected) return;
    Json j = Json::object();
    j.o["x"] = Json::num(x);
    j.o["y"] = Json::num(y);
    j.o["k"] = Json::str(k);
    queue_msg(server, "PING " + j.dump());
}

void NetSession::send_shout(World& w, const std::string& msg) {
    if (!net_shout_ok(msg)) return;
    if (!running || is_host) { w.shout(1, msg); return; }
    if (!connected) return;
    queue_msg(server, "SHOUT " + msg);
}

int NetSession::guest_count() const {
    int n = 0;
    for (const NetPeer& p : peers) if (p.greeted) n++;
    return n;
}

int NetSession::ping_ms() const {
    if (!running) return -1;
    if (!is_host) return connected ? server.rtt_ms : -1;
    if (guest_count() == 0) return 0;
    int hi = -1;
    for (const NetPeer& p : peers)
        if (p.greeted && p.rtt_ms >= 0 && p.rtt_ms > hi) hi = p.rtt_ms;
    return hi;
}

void NetSession::poll(float dt, World& w, const Input& local_in) {
    if (!running) return;
    int64_t now_ms = steady_now_ms();
    if (is_host) {
        for (;;) {
            int cfd = (int)accept(listen_fd, nullptr, nullptr);
            if (cfd < 0) break;
            set_nonblock(cfd);
            NetPeer np{};
            np.fd = cfd;
            np.pid = next_pid++;
            peers.push_back(std::move(np));
        }
        sync_acc += dt;
        bool send_snap = (sync_acc >= NET_SYNC_INTERVAL);
        if (send_snap) sync_acc = 0.0f;
        rtt_acc += dt;
        bool send_rtt = (rtt_acc >= NET_RTT_INTERVAL);
        if (send_rtt) rtt_acc = 0.0f;

        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (!pump_rx(p)) {
                if (p.greeted) w.party_leave(p.pid, p.joined);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue;
            }
            std::string msg;
            bool drop = false;
            while (pop_msg(p, msg)) {
                if (!p.greeted) {
                    if (msg == "MICRORPG " + version) {
                        p.greeted = true;
                        queue_msg(p, "OK");
                        w.party_join(p.pid, "Ally" + std::to_string(p.pid), "Warrior");
                        queue_msg(p, "SNAP " + save_text(w));
                        send_rtt_probe(p, now_ms);
                    } else {
                        queue_msg(p, "VERSION " + version);
                        flush_tx(p);
                        drop = true;
                        break;
                    }
                } else if (msg.rfind("RTT ", 0) == 0) {
                    queue_msg(p, "RTTACK " + msg.substr(4));
                } else if (msg.rfind("RTTACK ", 0) == 0) {
                    handle_rtt_ack(p, msg.substr(7), now_ms);
                } else if (msg.rfind("JOIN ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(5), j) && j.type == Json::OBJ) {
                        std::string nm = j.get("name") ? j.get("name")->s : "Ally";
                        std::string cl = j.get("cls") ? j.get("cls")->s : "Warrior";
                        w.party_leave(p.pid, false); // the "Ally" placeholder of the greeting is not kept
                        w.party_join(p.pid, nm, cl);
                        p.joined = true;
                    }
                } else if (msg.rfind("PING ", 0) == 0) { // port: net.gd req_ping
                    Json j;
                    if (Json::parse(msg.substr(5), j) && j.type == Json::OBJ && j.get("x") && j.get("y") && j.get("k"))
                        w.add_ping(p.pid, (float)j.get("x")->n, (float)j.get("y")->n, j.get("k")->s.substr(0, 6));
                } else if (msg.rfind("SHOUT ", 0) == 0) { // port: net.gd req_callout
                    std::string text = msg.substr(6);
                    if (net_shout_ok(text)) w.shout(p.pid, text);
                } else if (msg.rfind("IN ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(3), j) && j.type == Json::OBJ) {
                        if (auto* v = j.get("dx")) p.last_in.dx = (float)v->n;
                        if (auto* v = j.get("dy")) p.last_in.dy = (float)v->n;
                        if (auto* v = j.get("atk")) p.last_in.attack = v->b;
                        if (auto* v = j.get("pot")) p.last_in.potion = v->b;
                    }
                }
            }
            if (drop) { close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue; }
            if (p.greeted) w.party_input(p.pid, p.last_in);
        }
        std::string snap_payload;
        if (send_snap && guest_count() > 0) snap_payload = "SNAP " + save_text(w);
        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (send_snap && p.greeted && !snap_payload.empty()) queue_msg(p, snap_payload);
            if (send_rtt && p.greeted) send_rtt_probe(p, now_ms);
            if (!flush_tx(p)) {
                if (p.greeted) w.party_leave(p.pid, p.joined);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i);
            }
        }
        status = "Hosting :" + std::to_string(port) + " (" + std::to_string(guest_count()) + " guests)";
    } else {
        bool tx_ok = flush_tx(server);
        bool rx_ok = pump_rx(server);
        std::string msg;
        while (pop_msg(server, msg)) {
            if (msg == "OK") {
                connected = true;
                server.greeted = true;
                status = "Connected to host";
                Json jj = Json::object();
                jj.o["name"] = Json::str(local_name);
                jj.o["cls"] = Json::str(local_cls);
                queue_msg(server, "JOIN " + jj.dump());
                send_rtt_probe(server, now_ms);
                flush_tx(server);
            } else if (msg.rfind("RTT ", 0) == 0) {
                queue_msg(server, "RTTACK " + msg.substr(4));
                flush_tx(server);
            } else if (msg.rfind("RTTACK ", 0) == 0) {
                handle_rtt_ack(server, msg.substr(7), now_ms);
            } else if (msg.rfind("VERSION ", 0) == 0) {
                error = "Version mismatch: host runs " + msg.substr(8) + ", you run " + version;
                close();
                return;
            } else if (msg.rfind("SNAP ", 0) == 0) {
                World fresh;
                if (load_text(msg.substr(5), fresh)) {
                    w = std::move(fresh);
                    snapshots_rx++;
                }
            }
        }
        if (!tx_ok || !rx_ok) {
            if (error.empty()) error = "Disconnected from host";
            close();
            return;
        }
        if (connected) {
            rtt_acc += dt;
            if (rtt_acc >= NET_RTT_INTERVAL) {
                rtt_acc = 0.0f;
                send_rtt_probe(server, now_ms);
                flush_tx(server);
            }
            sync_acc += dt;
            if (sync_acc >= NET_SYNC_INTERVAL) {
                sync_acc = 0.0f;
                Json j = Json::object();
                j.o["dx"] = Json::num(local_in.dx);
                j.o["dy"] = Json::num(local_in.dy);
                j.o["atk"] = Json::boolean(local_in.attack);
                queue_msg(server, "IN " + j.dump());
                flush_tx(server);
            }
        }
    }
}

// ---------- addresses (port: main.gd _my_addresses, clean_addr, _join_go) ----------
namespace {
std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }
} // namespace

std::string net_addr_label(const std::string& iface_name, const std::string& ip) {
    std::string nm = lower(iface_name);
    if (starts(nm, "lo") || has(nm, "loopback") || has(nm, "docker") || has(nm, "veth") || has(nm, "virbr") ||
        has(nm, "podman") || starts(nm, "br-"))
        return "";
    if (ip.empty() || has(ip, ":") || starts(ip, "127.") || starts(ip, "169.254.")) return "";
    if (starts(nm, "zt") || has(nm, "zerotier")) return "ZeroTier";
    if (has(nm, "radmin") || starts(ip, "26.")) return "Radmin VPN";
    if (has(nm, "hamachi") || starts(nm, "ham")) return "Hamachi";
    if (has(nm, "tailscale")) return "Tailscale";
    return "LAN";
}

std::vector<NetAddr> net_local_addresses() {
    std::vector<NetAddr> out;
    auto add = [&](const std::string& name, const std::string& ip) {
        std::string lbl = net_addr_label(name, ip);
        if (lbl.empty()) return;
        for (const NetAddr& a : out) if (a.ip == ip) return;
        out.push_back({ip, lbl});
    };
#ifdef _WIN32
    wsa_init(); // no interface names here: the address alone tells a Radmin VPN one (26.x)
    char host[256] = {};
    if (gethostname(host, sizeof host) == 0) {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        if (getaddrinfo(host, nullptr, &hints, &res) == 0) {
            for (addrinfo* p = res; p; p = p->ai_next) {
                char buf[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ai_addr)->sin_addr, buf, sizeof buf);
                add("", buf);
            }
            freeaddrinfo(res);
        }
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (ifaddrs* p = list; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || !p->ifa_name) continue;
            char buf[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ifa_addr)->sin_addr, buf, sizeof buf);
            add(p->ifa_name, buf);
        }
        freeifaddrs(list);
    }
#endif
    std::stable_sort(out.begin(), out.end(), [](const NetAddr& a, const NetAddr& b) { return a.label != "LAN" && b.label == "LAN"; });
    if (out.size() > 3) out.resize(3);
    return out;
}

std::string net_clean_addr(const std::string& text) {
    size_t a = text.find_first_not_of(" \t\r\n");
    std::string s = a == std::string::npos ? "" : text.substr(a);
    for (const char* pre : {"https://", "http://", "udp://", "enet://", "tcp://"})
        if (starts(s, pre)) s = s.substr(std::strlen(pre));
    s = s.substr(0, s.find_first_of("\n"));
    a = s.find_first_not_of(" \t\r");
    s = a == std::string::npos ? "" : s.substr(a);
    s = s.substr(0, s.find_first_of(" \t\r/"));
    std::string out;
    for (char c : s)
        if (std::isalnum((unsigned char)c) || c == '.' || c == '-' || c == ':' || c == '_') out += c;
    return out.substr(0, 40);
}

void net_split_addr(const std::string& addr, std::string& ip, uint16_t& port) {
    ip = addr;
    port = NET_DEFAULT_PORT;
    size_t c = addr.find(':');
    if (c == std::string::npos || addr.find(':', c + 1) != std::string::npos) return;
    std::string tail = addr.substr(c + 1);
    if (tail.empty() || tail.find_first_not_of("0123456789") != std::string::npos || tail.size() > 5) return;
    port = (uint16_t)std::clamp(std::atoi(tail.c_str()), 1, 65535);
    ip = addr.substr(0, c);
}
