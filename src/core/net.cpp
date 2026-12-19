// Authoritative LAN Multiplayer over non-blocking POSIX TCP sockets.
#include "net.h"
#include "json.h"
#include "save.h"
#include "world.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <tuple>
#include <type_traits>
#include <unordered_map>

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

// ---------- compact binary delta sync (SYNC) ----------
// Avoids serializing 70k map tiles + 1,300 sleeping enemies as JSON 20x/second on high floors.
struct BinWr {
    std::string buf;
    template <class T> void pod(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        const char* p = reinterpret_cast<const char*>(&v);
        buf.append(p, sizeof(T));
    }
    void u8(uint8_t v) { pod(v); }
    void i16(int16_t v) { pod(v); }
    void u16(uint16_t v) { pod(v); }
    void u32(uint32_t v) { pod(v); }
    void i32(int32_t v) { pod(v); }
    void f32(float v) { pod(v); }
    void str(const std::string& s) {
        uint16_t n = (uint16_t)std::min<size_t>(s.size(), 65535);
        u16(n);
        buf.append(s.data(), n);
    }
};

struct BinRd {
    const char* p = nullptr;
    size_t len = 0, pos = 0;
    bool ok = true;
    template <class T> T pod() {
        static_assert(std::is_trivially_copyable_v<T>);
        T v{};
        if (pos + sizeof(T) > len) { ok = false; return v; }
        std::memcpy(&v, p + pos, sizeof(T));
        pos += sizeof(T);
        return v;
    }
    uint8_t u8() { return pod<uint8_t>(); }
    int16_t i16() { return pod<int16_t>(); }
    uint16_t u16() { return pod<uint16_t>(); }
    uint32_t u32() { return pod<uint32_t>(); }
    int32_t i32() { return pod<int32_t>(); }
    float f32() { return pod<float>(); }
    std::string str() {
        uint16_t n = u16();
        if (!ok || pos + n > len) { ok = false; return {}; }
        std::string s(p + pos, n);
        pos += n;
        return s;
    }
};

uint64_t hash_items_sig(const std::vector<Item>& items) {
    uint64_t h = 14695981039346656037ull ^ (uint64_t)items.size();
    auto mix = [&](uint64_t v) { h ^= v; h *= 1099511628211ull; };
    for (const Item& it : items) {
        mix((uint64_t)(unsigned char)it.k);
        mix((uint64_t)(int)(it.x * 100.0f));
        mix((uint64_t)(int)(it.y * 100.0f));
        mix((uint64_t)it.v);
        mix((uint64_t)it.sec | ((uint64_t)it.mim << 1));
    }
    return h;
}

void write_gear(BinWr& w, const Gear& g) {
    w.i32(g.slot); w.u8((uint8_t)g.lk); w.str(g.kind);
    w.i32(g.tier); w.i32(g.v); w.i32(g.up); w.i32(g.v0);
    w.str(g.asp); w.str(g.set_k); w.str(g.rs); w.str(g.name);
}

void read_gear(BinRd& r, Gear& g) {
    g.slot = r.i32(); g.lk = r.u8() != 0; g.kind = r.str();
    g.tier = r.i32(); g.v = r.i32(); g.up = r.i32(); g.v0 = r.i32();
    g.asp = r.str(); g.set_k = r.str(); g.rs = r.str(); g.name = r.str();
}

std::string build_sync_delta(NetSession& ns, const World& w) {
    BinWr b;
    b.buf.reserve(4096);
    b.buf.append("SYNC ", 5);

    // 1. World scalars
    b.i32((int32_t)w.tick_n);
    b.f32(w.time_s);
    b.i32(w.floor_kills);
    b.i32(w.need_kills);
    b.f32(w.void_t);
    b.u32(w.fx_seq);
    b.u8((uint8_t)w.won);
    b.str(w.log_line);

    // Reaper, trial, bounty, event live status
    b.u8((uint8_t)(w.reaper.active | (w.reaper.on << 1)));
    b.f32(w.reaper.left); b.f32(w.reaper.x); b.f32(w.reaper.y);
    b.u8((uint8_t)w.trial.present); b.f32(w.trial.chg); b.i32(w.trial.wave); b.i32(w.trial.left);
    b.i32(w.bounty.have); b.u8((uint8_t)(w.bounty.done | (w.bounty.fail << 1)));
    b.f32(w.event.t); b.i32(w.event.wave); b.i32(w.event.left); b.u8((uint8_t)w.event.done);

    // 2. Host hero live state
    const Hero& h = w.hero;
    b.f32(h.x); b.f32(h.y); b.f32(h.fx); b.f32(h.fy);
    b.i32(h.hp); b.i32(h.max_hp); b.i32(h.atk); b.i32(h.def);
    b.f32(h.mp); b.f32(h.max_mp); b.f32(h.sta);
    b.i32(h.lv); b.i32(h.xp); b.i32(h.gold); b.i32(h.kills); b.i32(h.pot);
    b.u8((uint8_t)(h.alive | (h.has_pet << 1) | (h.winded << 2)));
    b.f32(h.flash); b.f32(h.cd); b.f32(h.invuln); b.f32(h.dash_t); b.f32(h.skill_cd);
    for (float sc : h.sp_cd) b.f32(sc);
    b.i32(h.ult); b.i32(h.combo); b.f32(h.combo_t);
    b.f32(h.poison_t); b.f32(h.slow_t); b.f32(h.rage_t); b.f32(h.haste_t);
    b.f32(h.guard_t); b.f32(h.hide_t); b.f32(h.angel_t); b.f32(h.ward_t);
    b.f32(h.renew_t); b.f32(h.spirit_t); b.f32(h.grace_t); b.f32(h.wind_t);
    b.f32(h.prot_t); b.i32(h.bone); b.f32(h.bone_t); b.f32(h.doom_t);
    b.str(h.pyl); b.f32(h.pyl_t);
    b.f32(h.pet_x); b.f32(h.pet_y);

    // 3. Party heroes
    b.u16((uint16_t)w.party.size());
    for (const PartyHero& ph : w.party) {
        b.i32(ph.pid); b.str(ph.name); b.str(ph.cls);
        b.f32(ph.x); b.f32(ph.y); b.f32(ph.fx); b.f32(ph.fy);
        b.i32(ph.hp); b.i32(ph.max_hp); b.i32(ph.atk); b.i32(ph.def);
        b.i32(ph.lv); b.i32(ph.pot); b.f32(ph.spd); b.f32(ph.flash);
        b.u8((uint8_t)ph.alive);
        b.i16((int16_t)std::clamp(ph.ping_ms, -1, 30000));
    }

    // 4. Pings
    b.u16((uint16_t)w.pings.size());
    for (const Ping& g : w.pings) {
        b.f32(g.x); b.f32(g.y); b.f32(g.t); b.str(g.k); b.i32(g.pid); b.u32(g.n); b.str(g.nm);
    }

    // 5. Runes
    b.u16((uint16_t)w.runes.size());
    for (const Rune& ru : w.runes) { b.f32(ru.x); b.f32(ru.y); b.i32(ru.st); b.f32(ru.chg); }

    // 6. Shots, slashes, zones, grounds, minions
    b.u16((uint16_t)w.shots.size());
    for (const Shot& s : w.shots) {
        b.f32(s.x); b.f32(s.y); b.f32(s.vx); b.f32(s.vy); b.f32(s.t);
        b.i32(s.dmg); b.i32(s.el); b.u32(s.seq); b.u8((uint8_t)s.look);
        b.u8((uint8_t)(s.from_hero | (s.crit << 1)));
    }
    b.u16((uint16_t)w.slashes.size());
    for (const Slash& sl : w.slashes) {
        b.f32(sl.x); b.f32(sl.y); b.f32(sl.rad); b.f32(sl.t);
        b.f32(sl.ox); b.f32(sl.oy); b.f32(sl.bx); b.f32(sl.by);
        b.i32(sl.n); b.u32(sl.seq); b.u8((uint8_t)sl.swing); b.u8((uint8_t)sl.fx);
        b.u8((uint8_t)(sl.crit | (sl.mine << 1) | (sl.bolt << 2)));
    }
    b.u16((uint16_t)w.zones.size());
    for (const Zone& z : w.zones) {
        b.f32(z.x); b.f32(z.y); b.f32(z.rad); b.f32(z.t); b.f32(z.max);
        b.u8((uint8_t)(z.slow | (z.soak << 1)));
    }
    b.u16((uint16_t)w.grounds.size());
    for (const Ground& g : w.grounds) {
        b.u8((uint8_t)g.kind); b.f32(g.x); b.f32(g.y); b.f32(g.t); b.f32(g.life); b.f32(g.r);
    }
    b.u16((uint16_t)w.minions.size());
    for (const Minion& m : w.minions) {
        b.str(m.mk); b.f32(m.x); b.f32(m.y); b.f32(m.t); b.f32(m.life); b.f32(m.hit_t);
        b.i32(m.hp); b.i32(m.mhp); b.f32(m.r); b.u8((uint8_t)(m.army | (m.merc << 1) | (m.fade << 2)));
    }

    // 7. Map tile deltas (only when doors open, braziers light, shrines used)
    std::vector<std::tuple<uint16_t, uint16_t, uint8_t>> tdiffs;
    if (ns.last_sync_floor == w.floor_num && ns.last_sync_seed == w.map_seed &&
        ns.last_sync_tiles.size() == w.map.t.size()) {
        if (ns.last_sync_map_rev != w.map.rev) {
            for (size_t idx = 0; idx < w.map.t.size(); idx++) {
                if (w.map.t[idx] != ns.last_sync_tiles[idx]) {
                    tdiffs.emplace_back((uint16_t)(idx % (size_t)w.map.w), (uint16_t)(idx / (size_t)w.map.w), (uint8_t)w.map.t[idx]);
                    ns.last_sync_tiles[idx] = w.map.t[idx];
                }
            }
            ns.last_sync_map_rev = w.map.rev;
        }
    } else {
        ns.last_sync_tiles = w.map.t;
        ns.last_sync_map_rev = w.map.rev;
    }
    b.u16((uint16_t)std::min<size_t>(tdiffs.size(), 65535));
    for (size_t i = 0; i < tdiffs.size() && i < 65535; i++) {
        b.u16(std::get<0>(tdiffs[i])); b.u16(std::get<1>(tdiffs[i])); b.u8(std::get<2>(tdiffs[i]));
    }

    // 8. Items (only transmitted when the item list changed)
    uint64_t isig = hash_items_sig(w.items);
    if (isig != ns.last_sync_items_sig) {
        ns.last_sync_items_sig = isig;
        b.u8(1);
        b.u16((uint16_t)std::min<size_t>(w.items.size(), 65535));
        for (size_t i = 0; i < w.items.size() && i < 65535; i++) {
            const Item& it = w.items[i];
            b.u8((uint8_t)it.k); b.f32(it.x); b.f32(it.y); b.i32(it.v);
            b.u8((uint8_t)(it.sec | (it.mim << 1))); b.str(it.mk);
            if (it.k == 'G' || it.k == 'M') write_gear(b, it.gear);
        }
    } else {
        b.u8(0);
    }

    // 9. Interest-managed enemies: removed IDs + only awake/nearby/boss/nemesis/wanted enemies
    std::vector<int> cur_eids;
    cur_eids.reserve(w.enemies.size());
    for (const Enemy& e : w.enemies) cur_eids.push_back(e.id);
    std::sort(cur_eids.begin(), cur_eids.end());

    std::vector<int> prev_eids;
    std::vector<int> removed;
    if (ns.last_sync_floor == w.floor_num && ns.last_sync_seed == w.map_seed) {
        prev_eids = ns.last_sync_eids;
        size_t a = 0, c = 0;
        while (a < prev_eids.size() && c < cur_eids.size()) {
            if (prev_eids[a] < cur_eids[c]) { removed.push_back(prev_eids[a]); a++; }
            else if (prev_eids[a] > cur_eids[c]) { c++; }
            else { a++; c++; }
        }
        while (a < prev_eids.size()) removed.push_back(prev_eids[a++]);
    }
    ns.last_sync_eids = std::move(cur_eids);
    ns.last_sync_floor = w.floor_num;
    ns.last_sync_seed = w.map_seed;

    b.u16((uint16_t)std::min<size_t>(removed.size(), 65535));
    for (size_t i = 0; i < removed.size() && i < 65535; i++) b.i32(removed[i]);

    constexpr float INTEREST_R2 = 30.0f * 30.0f;
    auto near_any_hero = [&](float x, float y) -> bool {
        float dx = x - w.hero.x, dy = y - w.hero.y;
        if (dx * dx + dy * dy <= INTEREST_R2) return true;
        for (const PartyHero& ph : w.party) {
            dx = x - ph.x; dy = y - ph.y;
            if (dx * dx + dy * dy <= INTEREST_R2) return true;
        }
        return false;
    };

    std::vector<const Enemy*> active;
    active.reserve(64);
    for (const Enemy& e : w.enemies) {
        if (e.boss || e.nem > 0 || e.wanted || near_any_hero(e.x, e.y))
            active.push_back(&e);
    }
    b.u16((uint16_t)std::min<size_t>(active.size(), 65535));
    for (size_t i = 0; i < active.size() && i < 65535; i++) {
        const Enemy& e = *active[i];
        bool is_new = !std::binary_search(prev_eids.begin(), prev_eids.end(), e.id);
        b.i32(e.id); b.u8((uint8_t)e.k); b.u8((uint8_t)e.ai);
        b.f32(e.x); b.f32(e.y); b.i32(e.hp); b.i32(e.max_hp);
        b.f32(e.flash); b.f32(e.stun_t); b.f32(e.burn_t); b.f32(e.psn_t); b.f32(e.slow_t);
        b.f32(e.tele_t); b.f32(e.chg_t); b.f32(e.chg_dx); b.f32(e.chg_dy);
        b.f32(e.face_x); b.f32(e.face_y); b.f32(e.fuse); b.f32(e.cr_t);
        b.i32(e.shd); b.i32(e.boss_kind); b.i32(e.rk); b.i32(e.nem);
        uint16_t fl = (uint16_t)((e.chase ? 1 : 0) | (e.asleep ? 2 : 0) | (e.boss ? 4 : 0) | (e.elite ? 8 : 0) |
                                 (e.enr ? 16 : 0) | (e.mim ? 32 : 0) | (e.wanted ? 64 : 0) | (e.minion ? 128 : 0) |
                                 (e.stk ? 256 : 0) | (is_new ? 512 : 0));
        b.u16(fl);
        if (is_new) { b.str(e.name); b.str(e.affix); b.str(e.affix2); }
    }
    return b.buf;
}

bool apply_sync_delta(World& w, const char* data, size_t len) {
    BinRd r{data, len, 0, true};
    w.tick_n = r.i32();
    w.time_s = r.f32();
    w.floor_kills = r.i32();
    w.need_kills = r.i32();
    w.void_t = r.f32();
    w.fx_seq = r.u32();
    w.won = r.u8() != 0;
    w.log_line = r.str();

    uint8_t rpf = r.u8();
    w.reaper.active = (rpf & 1) != 0; w.reaper.on = (rpf & 2) != 0;
    w.reaper.left = r.f32(); w.reaper.x = r.f32(); w.reaper.y = r.f32();
    w.trial.present = r.u8() != 0; w.trial.chg = r.f32(); w.trial.wave = r.i32(); w.trial.left = r.i32();
    w.bounty.have = r.i32(); uint8_t bnf = r.u8();
    w.bounty.done = (bnf & 1) != 0; w.bounty.fail = (bnf & 2) != 0;
    w.event.t = r.f32(); w.event.wave = r.i32(); w.event.left = r.i32(); w.event.done = r.u8() != 0;

    Hero& h = w.hero;
    h.x = r.f32(); h.y = r.f32(); h.fx = r.f32(); h.fy = r.f32();
    h.hp = r.i32(); h.max_hp = r.i32(); h.atk = r.i32(); h.def = r.i32();
    h.mp = r.f32(); h.max_mp = r.f32(); h.sta = r.f32();
    h.lv = r.i32(); h.xp = r.i32(); h.gold = r.i32(); h.kills = r.i32(); h.pot = r.i32();
    uint8_t hf = r.u8();
    h.alive = (hf & 1) != 0; h.has_pet = (hf & 2) != 0; h.winded = (hf & 4) != 0;
    h.flash = r.f32(); h.cd = r.f32(); h.invuln = r.f32(); h.dash_t = r.f32(); h.skill_cd = r.f32();
    for (float& sc : h.sp_cd) sc = r.f32();
    h.ult = r.i32(); h.combo = r.i32(); h.combo_t = r.f32();
    h.poison_t = r.f32(); h.slow_t = r.f32(); h.rage_t = r.f32(); h.haste_t = r.f32();
    h.guard_t = r.f32(); h.hide_t = r.f32(); h.angel_t = r.f32(); h.ward_t = r.f32();
    h.renew_t = r.f32(); h.spirit_t = r.f32(); h.grace_t = r.f32(); h.wind_t = r.f32();
    h.prot_t = r.f32(); h.bone = r.i32(); h.bone_t = r.f32(); h.doom_t = r.f32();
    h.pyl = r.str(); h.pyl_t = r.f32();
    h.pet_x = r.f32(); h.pet_y = r.f32();

    uint16_t pn = r.u16();
    if (!r.ok) return false;
    w.party.resize(pn);
    for (uint16_t i = 0; i < pn; i++) {
        PartyHero& ph = w.party[i];
        ph.pid = r.i32(); ph.name = r.str(); ph.cls = r.str();
        ph.x = r.f32(); ph.y = r.f32(); ph.fx = r.f32(); ph.fy = r.f32();
        ph.hp = r.i32(); ph.max_hp = r.i32(); ph.atk = r.i32(); ph.def = r.i32();
        ph.lv = r.i32(); ph.pot = r.i32(); ph.spd = r.f32(); ph.flash = r.f32();
        ph.alive = r.u8() != 0;
        ph.ping_ms = (int)r.i16();
        if (ph.gear[WEAPON].kind.empty()) {
            ph.gear[WEAPON].slot = WEAPON;
            ph.gear[WEAPON].kind = std::string(items::class_weapons(ph.cls)[0]);
        }
    }

    uint16_t gn = r.u16();
    if (!r.ok) return false;
    w.pings.resize(gn);
    for (uint16_t i = 0; i < gn; i++) {
        Ping& g = w.pings[i];
        g.x = r.f32(); g.y = r.f32(); g.t = r.f32(); g.k = r.str(); g.pid = r.i32(); g.n = r.u32(); g.nm = r.str();
    }

    uint16_t rn = r.u16();
    if (!r.ok) return false;
    w.runes.resize(rn);
    for (uint16_t i = 0; i < rn; i++) {
        Rune& ru = w.runes[i];
        ru.x = r.f32(); ru.y = r.f32(); ru.st = r.i32(); ru.chg = r.f32();
    }

    uint16_t sn = r.u16();
    if (!r.ok) return false;
    w.shots.resize(sn);
    for (uint16_t i = 0; i < sn; i++) {
        Shot& s = w.shots[i];
        s.x = r.f32(); s.y = r.f32(); s.vx = r.f32(); s.vy = r.f32(); s.t = r.f32();
        s.dmg = r.i32(); s.el = r.i32(); s.seq = r.u32(); s.look = (char)r.u8();
        uint8_t sf = r.u8(); s.from_hero = (sf & 1) != 0; s.crit = (sf & 2) != 0;
    }

    uint16_t sln = r.u16();
    if (!r.ok) return false;
    w.slashes.resize(sln);
    for (uint16_t i = 0; i < sln; i++) {
        Slash& sl = w.slashes[i];
        sl.x = r.f32(); sl.y = r.f32(); sl.rad = r.f32(); sl.t = r.f32();
        sl.ox = r.f32(); sl.oy = r.f32(); sl.bx = r.f32(); sl.by = r.f32();
        sl.n = r.i32(); sl.seq = r.u32(); sl.swing = (char)r.u8(); sl.fx = (char)r.u8();
        uint8_t slf = r.u8(); sl.crit = (slf & 1) != 0; sl.mine = (slf & 2) != 0; sl.bolt = (slf & 4) != 0;
    }

    uint16_t zn = r.u16();
    if (!r.ok) return false;
    w.zones.resize(zn);
    for (uint16_t i = 0; i < zn; i++) {
        Zone& z = w.zones[i];
        z.x = r.f32(); z.y = r.f32(); z.rad = r.f32(); z.t = r.f32(); z.max = r.f32();
        uint8_t zf = r.u8(); z.slow = (zf & 1) != 0; z.soak = (zf & 2) != 0;
    }

    uint16_t grn = r.u16();
    if (!r.ok) return false;
    w.grounds.resize(grn);
    for (uint16_t i = 0; i < grn; i++) {
        Ground& g = w.grounds[i];
        g.kind = (GroundKind)r.u8(); g.x = r.f32(); g.y = r.f32(); g.t = r.f32(); g.life = r.f32(); g.r = r.f32();
    }

    uint16_t mn = r.u16();
    if (!r.ok) return false;
    w.minions.resize(mn);
    for (uint16_t i = 0; i < mn; i++) {
        Minion& m = w.minions[i];
        m.mk = r.str(); m.x = r.f32(); m.y = r.f32(); m.t = r.f32(); m.life = r.f32(); m.hit_t = r.f32();
        m.hp = r.i32(); m.mhp = r.i32(); m.r = r.f32();
        uint8_t mf = r.u8(); m.army = (mf & 1) != 0; m.merc = (mf & 2) != 0; m.fade = (mf & 4) != 0;
    }

    uint16_t tdn = r.u16();
    if (!r.ok) return false;
    for (uint16_t i = 0; i < tdn; i++) {
        uint16_t tx = r.u16(), ty = r.u16();
        char ch = (char)r.u8();
        if (w.map.inside((int)tx, (int)ty)) w.map.set((int)tx, (int)ty, ch);
    }

    uint8_t has_items = r.u8();
    if (!r.ok) return false;
    if (has_items) {
        uint16_t in = r.u16();
        if (!r.ok) return false;
        w.items.resize(in);
        for (uint16_t i = 0; i < in; i++) {
            Item& it = w.items[i];
            it = Item{};
            it.k = (char)r.u8(); it.x = r.f32(); it.y = r.f32(); it.v = r.i32();
            uint8_t itf = r.u8(); it.sec = (itf & 1) != 0; it.mim = (itf & 2) != 0;
            it.mk = r.str();
            if (it.k == 'G' || it.k == 'M') read_gear(r, it.gear);
        }
    }

    // Apply removed enemies
    uint16_t rmn = r.u16();
    if (!r.ok) return false;
    if (rmn > 0) {
        std::vector<int> dead(rmn);
        for (uint16_t i = 0; i < rmn; i++) dead[i] = r.i32();
        if (!r.ok) return false;
        std::sort(dead.begin(), dead.end());
        std::erase_if(w.enemies, [&](const Enemy& e) {
            return std::binary_search(dead.begin(), dead.end(), e.id);
        });
    }

    // Apply active/nearby enemies in-place
    uint16_t en = r.u16();
    if (!r.ok) return false;
    std::unordered_map<int, size_t> by_id;
    by_id.reserve(w.enemies.size() * 2 + 16);
    for (size_t i = 0; i < w.enemies.size(); i++) by_id[w.enemies[i].id] = i;
    for (uint16_t i = 0; i < en; i++) {
        int id = r.i32();
        auto it = by_id.find(id);
        Enemy* ep = nullptr;
        if (it != by_id.end()) {
            ep = &w.enemies[it->second];
        } else {
            w.enemies.emplace_back();
            by_id[id] = w.enemies.size() - 1;
            ep = &w.enemies.back();
        }
        Enemy& e = *ep;
        e.id = id;
        e.k = (char)r.u8();
        e.ai = (Ai)r.u8();
        e.x = r.f32(); e.y = r.f32(); e.hp = r.i32(); e.max_hp = r.i32();
        e.flash = r.f32(); e.stun_t = r.f32(); e.burn_t = r.f32(); e.psn_t = r.f32(); e.slow_t = r.f32();
        e.tele_t = r.f32(); e.chg_t = r.f32(); e.chg_dx = r.f32(); e.chg_dy = r.f32();
        e.face_x = r.f32(); e.face_y = r.f32(); e.fuse = r.f32(); e.cr_t = r.f32();
        e.shd = r.i32(); e.boss_kind = r.i32(); e.rk = r.i32(); e.nem = r.i32();
        uint16_t fl = r.u16();
        e.chase = (fl & 1) != 0; e.asleep = (fl & 2) != 0; e.boss = (fl & 4) != 0; e.elite = (fl & 8) != 0;
        e.enr = (fl & 16) != 0; e.mim = (fl & 32) != 0; e.wanted = (fl & 64) != 0; e.minion = (fl & 128) != 0;
        e.stk = (fl & 256) != 0;
        if (fl & 512) { e.name = r.str(); e.affix = r.str(); e.affix2 = r.str(); }
        if (!r.ok) return false;
    }
    w.refresh_visibility();
    return r.ok;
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
    local_pid = 1;
    offers_in = false;
    picked = false;
    offers.clear();
    pick_error.clear();
    port = 0;
    sync_acc = 0.0f;
    rtt_acc = 0.0f;
    party_acc = 0.0f;
    pending_pot = false;
    pending_door = false;
    sent_dx = 0.0f;
    sent_dy = 0.0f;
    sent_ax = 0.0f;
    sent_ay = 0.0f;
    sent_atk = false;
    smooth_on = false;
    sm_time_s = 0.0;
    sm_server_time_s = 0.0f;
    sm_hero = SmoothPos{};
    sm_party.clear();
    sm_enemies.clear();
    last_sync_bytes = 0;
    last_sync_floor = -1;
    last_sync_seed = 0;
    last_sync_map_rev = -1;
    last_sync_tiles.clear();
    last_sync_eids.clear();
    last_sync_items_sig = 0;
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

void NetSession::pick_saved(const std::string& hid) {
    if (!running || is_host || !connected || hid.empty()) return;
    pick_error.clear();
    Json j = Json::object();
    j.o["hid"] = Json::str(hid);
    queue_msg(server, "PICK " + j.dump());
    flush_tx(server);
}

void NetSession::pick_new(const std::string& name, const std::string& cls) {
    if (!running || is_host || !connected) return;
    pick_error.clear();
    Json j = Json::object();
    j.o["name"] = Json::str(name);
    j.o["cls"] = Json::str(cls);
    queue_msg(server, "PICK " + j.dump());
    flush_tx(server);
}

void NetSession::delete_saved(const std::string& hid) {
    if (!running || is_host || !connected || hid.empty()) return;
    pick_error.clear();
    queue_msg(server, "DELHERO " + hid);
    flush_tx(server);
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
        if (send_snap) {
            sync_acc -= NET_SYNC_INTERVAL;
            if (sync_acc > NET_SYNC_INTERVAL) sync_acc = 0.0f;
        }
        rtt_acc += dt;
        bool send_rtt = (rtt_acc >= NET_RTT_INTERVAL);
        if (send_rtt) rtt_acc = 0.0f;

        auto send_offers_to = [&](NetPeer& p) {
            auto list = w.party_offers_for(p.owner, p.name);
            Json arr = Json::array();
            for (const HeroOffer& o : list) {
                Json jo = Json::object();
                jo.o["hid"] = Json::str(o.hid);
                jo.o["name"] = Json::str(o.name);
                jo.o["cls"] = Json::str(o.cls);
                jo.o["lv"] = Json::num(o.lv);
                jo.o["hp"] = Json::num(o.hp);
                jo.o["mhp"] = Json::num(o.max_hp);
                jo.o["fl"] = Json::num(o.fl);
                jo.o["gold"] = Json::num(o.gold);
                arr.a.push_back(std::move(jo));
            }
            queue_msg(p, "OFFERS " + arr.dump());
        };
        auto send_initial_snap = [&](NetPeer& p) {
            std::string full = "SNAP " + save_text(w);
            last_sync_bytes = full.size();
            queue_msg(p, full);
            p.has_snap = true;
            p.synced_floor = w.floor_num;
            p.synced_seed = w.map_seed;
            if (last_sync_floor != w.floor_num || last_sync_seed != w.map_seed) {
                last_sync_floor = w.floor_num;
                last_sync_seed = w.map_seed;
                last_sync_tiles = w.map.t;
                last_sync_map_rev = w.map.rev;
                last_sync_eids.clear();
                last_sync_eids.reserve(w.enemies.size());
                for (const Enemy& e : w.enemies) last_sync_eids.push_back(e.id);
                std::sort(last_sync_eids.begin(), last_sync_eids.end());
                last_sync_items_sig = hash_items_sig(w.items);
            }
        };

        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (!pump_rx(p)) {
                if (p.joined) w.party_leave(p.pid, true);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue;
            }
            std::string msg;
            bool drop = false;
            while (pop_msg(p, msg)) {
                if (!p.greeted) {
                    if (msg == "MICRORPG " + version) {
                        p.greeted = true;
                        queue_msg(p, "OK " + std::to_string(p.pid));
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
                } else if (msg.rfind("HELLO ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(6), j) && j.type == Json::OBJ) {
                        if (auto* v = j.get("owner")) p.owner = v->s.substr(0, 32);
                        if (auto* v = j.get("name")) p.name = v->s.substr(0, 24);
                    }
                    send_offers_to(p);
                } else if (msg.rfind("DELHERO ", 0) == 0) {
                    std::string hid = msg.substr(8);
                    if (!p.joined && !hid.empty()) w.party_delete_saved(hid, p.owner, p.name);
                    send_offers_to(p);
                } else if (msg.rfind("PICK ", 0) == 0) {
                    Json j;
                    if (!p.joined && Json::parse(msg.substr(5), j) && j.type == Json::OBJ) {
                        std::string hid = j.get("hid") ? j.get("hid")->s : "";
                        int rc = -1;
                        if (!hid.empty()) {
                            rc = w.party_join_saved(p.pid, hid, p.owner, p.name);
                        } else {
                            std::string nm = (j.get("name") && !j.get("name")->s.empty()) ? j.get("name")->s.substr(0, 24) : p.name;
                            std::string cl = j.get("cls") ? j.get("cls")->s : "Warrior";
                            rc = w.party_join_new(p.pid, p.owner, nm, cl);
                        }
                        if (rc >= 0) {
                            p.joined = true;
                            queue_msg(p, "PICKED");
                            send_initial_snap(p);
                        } else if (rc == -2) {
                            queue_msg(p, "PICKERR All 6 hero slots are full. Delete one first.");
                            send_offers_to(p);
                        } else if (!hid.empty()) {
                            queue_msg(p, "PICKERR Saved hero is no longer available.");
                            send_offers_to(p);
                        } else {
                            queue_msg(p, "PICKERR Party is full (6/6).");
                        }
                    }
                } else if (msg.rfind("JOIN ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(5), j) && j.type == Json::OBJ) {
                        std::string nm = j.get("name") ? j.get("name")->s : "Ally";
                        std::string cl = j.get("cls") ? j.get("cls")->s : "Warrior";
                        if (auto* v = j.get("owner")) p.owner = v->s.substr(0, 32);
                        p.name = nm;
                        w.party_leave(p.pid, false);
                        w.party_join(p.pid, nm, cl);
                        if (!p.owner.empty())
                            for (PartyHero& ph : w.party) if (ph.pid == p.pid) { ph.owner = p.owner; break; }
                        p.joined = true;
                        send_initial_snap(p);
                    }
                } else if (msg.rfind("PING ", 0) == 0) { // port: net.gd req_ping
                    Json j;
                    if (p.joined && Json::parse(msg.substr(5), j) && j.type == Json::OBJ && j.get("x") && j.get("y") && j.get("k"))
                        w.add_ping(p.pid, (float)j.get("x")->n, (float)j.get("y")->n, j.get("k")->s.substr(0, 6));
                } else if (msg.rfind("SHOUT ", 0) == 0) { // port: net.gd req_callout
                    std::string text = msg.substr(6);
                    if (p.joined && net_shout_ok(text)) w.shout(p.pid, text);
                } else if (msg.rfind("IN ", 0) == 0) {
                    Json j;
                    if (p.joined && Json::parse(msg.substr(3), j) && j.type == Json::OBJ) {
                        if (auto* v = j.get("dx")) p.last_in.dx = (float)v->n;
                        if (auto* v = j.get("dy")) p.last_in.dy = (float)v->n;
                        if (auto* v = j.get("ax")) p.last_in.aim_x = (float)v->n;
                        if (auto* v = j.get("ay")) p.last_in.aim_y = (float)v->n;
                        if (auto* v = j.get("atk")) p.last_in.attack = v->b;
                        if (auto* v = j.get("pot")) p.last_in.potion = p.last_in.potion || v->b;
                        if (auto* v = j.get("door")) p.last_in.door = p.last_in.door || v->b;
                    }
                }
            }
            if (drop) { close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue; }
            if (p.greeted && p.joined) {
                for (PartyHero& ph : w.party) if (ph.pid == p.pid) { ph.ping_ms = p.rtt_ms; break; }
            }
        }
        // Step guest heroes at fixed 60 Hz (TICK_DT) regardless of host render FPS (e.g. 3000 FPS vs 30 FPS)
        party_acc += std::min(dt, 0.25f);
        bool stepped_party = false;
        while (party_acc >= TICK_DT) {
            for (NetPeer& p : peers) {
                if (p.greeted && p.joined) {
                    w.party_input(p.pid, p.last_in);
                    p.last_in.potion = false;
                    p.last_in.door = false;
                    stepped_party = true;
                }
            }
            party_acc -= TICK_DT;
        }
        if (stepped_party) w.refresh_visibility();
        std::string full_payload;
        std::string delta_payload;
        if (send_snap && guest_count() > 0) {
            bool any_full = false, any_delta = false;
            for (const NetPeer& p : peers) {
                if (!p.greeted || !p.joined) continue;
                if (!p.has_snap || p.synced_floor != w.floor_num || p.synced_seed != w.map_seed) any_full = true;
                else any_delta = true;
            }
            if (any_full) {
                full_payload = "SNAP " + save_text(w);
                last_sync_bytes = full_payload.size();
                // Reset delta baseline to this new floor/state
                last_sync_floor = w.floor_num;
                last_sync_seed = w.map_seed;
                last_sync_tiles = w.map.t;
                last_sync_map_rev = w.map.rev;
                last_sync_eids.clear();
                last_sync_eids.reserve(w.enemies.size());
                for (const Enemy& e : w.enemies) last_sync_eids.push_back(e.id);
                std::sort(last_sync_eids.begin(), last_sync_eids.end());
                last_sync_items_sig = hash_items_sig(w.items);
            }
            if (any_delta) {
                delta_payload = build_sync_delta(*this, w);
                last_sync_bytes = delta_payload.size();
            }
        }
        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (send_snap && p.greeted && p.joined) {
                if (!p.has_snap || p.synced_floor != w.floor_num || p.synced_seed != w.map_seed) {
                    if (!full_payload.empty()) {
                        queue_msg(p, full_payload);
                        p.has_snap = true;
                        p.synced_floor = w.floor_num;
                        p.synced_seed = w.map_seed;
                    }
                } else if (!delta_payload.empty()) {
                    queue_msg(p, delta_payload);
                }
            }
            if (send_rtt && p.greeted) send_rtt_probe(p, now_ms);
            if (!flush_tx(p)) {
                if (p.joined) w.party_leave(p.pid, true);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i);
            }
        }
        status = "Hosting :" + std::to_string(port) + " (" + std::to_string(guest_count()) + " guests)";
    } else {
        bool tx_ok = flush_tx(server);
        bool rx_ok = pump_rx(server);
        std::string msg;
        while (pop_msg(server, msg)) {
            if (msg == "OK" || msg.rfind("OK ", 0) == 0) {
                connected = true;
                server.greeted = true;
                local_pid = (msg.size() > 3) ? std::max(2, std::atoi(msg.c_str() + 3)) : 2;
                status = "Connected to host";
                if (auto_join) {
                    Json jj = Json::object();
                    jj.o["name"] = Json::str(local_name);
                    jj.o["cls"] = Json::str(local_cls);
                    if (!local_owner.empty()) jj.o["owner"] = Json::str(local_owner);
                    queue_msg(server, "JOIN " + jj.dump());
                    picked = true;
                } else {
                    Json hj = Json::object();
                    hj.o["owner"] = Json::str(local_owner);
                    hj.o["name"] = Json::str(local_name);
                    queue_msg(server, "HELLO " + hj.dump());
                }
                send_rtt_probe(server, now_ms);
                flush_tx(server);
            } else if (msg.rfind("OFFERS ", 0) == 0) {
                Json arr;
                offers.clear();
                if (Json::parse(msg.substr(7), arr) && arr.type == Json::ARR) {
                    for (const Json& jo : arr.a) {
                        if (jo.type != Json::OBJ) continue;
                        HeroOffer o;
                        if (auto* v = jo.get("hid")) o.hid = v->s;
                        if (auto* v = jo.get("name")) o.name = v->s;
                        if (auto* v = jo.get("cls")) o.cls = v->s;
                        if (auto* v = jo.get("lv")) o.lv = (int)v->n;
                        if (auto* v = jo.get("hp")) o.hp = (int)v->n;
                        if (auto* v = jo.get("mhp")) o.max_hp = std::max(1, (int)v->n);
                        if (auto* v = jo.get("fl")) o.fl = (int)v->n;
                        if (auto* v = jo.get("gold")) o.gold = (int)v->n;
                        offers.push_back(std::move(o));
                    }
                }
                offers_in = true;
            } else if (msg == "PICKED") {
                picked = true;
                pick_error.clear();
            } else if (msg.rfind("PICKERR ", 0) == 0) {
                pick_error = msg.substr(8);
                picked = false;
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
                    last_sync_bytes = msg.size();
                    snapshots_rx++;
                    sm_time_s = (double)w.time_s;
                    sm_server_time_s = w.time_s;
                    sm_hero = {w.hero.x, w.hero.y, true};
                    sm_party.clear();
                    for (const PartyHero& ph : w.party) sm_party[ph.pid] = {ph.x, ph.y, true};
                    sm_enemies.clear();
                    for (const Enemy& e : w.enemies) sm_enemies[e.id] = {e.x, e.y, true};
                    smooth_on = true;
                    w.refresh_visibility();
                }
            } else if (msg.rfind("SYNC ", 0) == 0) {
                float vis_hx = w.hero.x, vis_hy = w.hero.y;
                std::unordered_map<int, V2> vis_party;
                std::unordered_map<int, V2> vis_enemies;
                if (smooth_on) {
                    vis_party.reserve(w.party.size() * 2 + 4);
                    for (const PartyHero& ph : w.party) vis_party[ph.pid] = {ph.x, ph.y};
                    vis_enemies.reserve(w.enemies.size() * 2 + 16);
                    for (const Enemy& e : w.enemies) vis_enemies[e.id] = {e.x, e.y};
                }
                if (apply_sync_delta(w, msg.data() + 5, msg.size() - 5)) {
                    last_sync_bytes = msg.size();
                    snapshots_rx++;
                    sm_server_time_s = w.time_s;
                    if (!smooth_on || std::fabs((double)w.time_s - sm_time_s) > 0.75) sm_time_s = (double)w.time_s;
                    else w.time_s = (float)sm_time_s;

                    sm_hero = {w.hero.x, w.hero.y, true};
                    if (smooth_on && std::hypot(w.hero.x - vis_hx, w.hero.y - vis_hy) < 3.5f) {
                        w.hero.x = vis_hx; w.hero.y = vis_hy;
                    }
                    for (PartyHero& ph : w.party) {
                        sm_party[ph.pid] = {ph.x, ph.y, true};
                        if (smooth_on) {
                            auto it = vis_party.find(ph.pid);
                            if (it != vis_party.end() && std::hypot(ph.x - it->second.x, ph.y - it->second.y) < 3.5f) {
                                ph.x = it->second.x; ph.y = it->second.y;
                            }
                        }
                    }
                    for (Enemy& e : w.enemies) {
                        sm_enemies[e.id] = {e.x, e.y, true};
                        if (smooth_on) {
                            auto it = vis_enemies.find(e.id);
                            if (it != vis_enemies.end() && std::hypot(e.x - it->second.x, e.y - it->second.y) < 3.5f) {
                                e.x = it->second.x; e.y = it->second.y;
                            }
                        }
                    }
                    if (sm_enemies.size() > w.enemies.size() * 2 + 64) {
                        std::unordered_map<int, SmoothPos> pruned;
                        pruned.reserve(w.enemies.size() * 2 + 16);
                        for (const Enemy& e : w.enemies) {
                            auto it = sm_enemies.find(e.id);
                            if (it != sm_enemies.end()) pruned[e.id] = it->second;
                        }
                        sm_enemies = std::move(pruned);
                    }
                    smooth_on = true;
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
            if (picked) {
                if (local_in.potion) pending_pot = true;
                if (local_in.door) pending_door = true;
                float ax = local_in.aim_x, ay = local_in.aim_y;
                float alen = std::hypot(ax, ay);
                if (alen > 0.01f) { ax /= alen; ay /= alen; }
                else { ax = 0.0f; ay = 0.0f; }
                bool aim_changed = local_in.attack && (std::fabs(ax - sent_ax) > 0.08f || std::fabs(ay - sent_ay) > 0.08f);
                bool changed = (std::fabs(local_in.dx - sent_dx) > 0.01f) ||
                               (std::fabs(local_in.dy - sent_dy) > 0.01f) ||
                               (local_in.attack != sent_atk) ||
                               aim_changed || pending_pot || pending_door;
                sync_acc += dt;
                if (changed || sync_acc >= NET_SYNC_INTERVAL) {
                    sync_acc = 0.0f;
                    sent_dx = local_in.dx;
                    sent_dy = local_in.dy;
                    sent_ax = ax;
                    sent_ay = ay;
                    sent_atk = local_in.attack;
                    Json j = Json::object();
                    j.o["dx"] = Json::num(local_in.dx);
                    j.o["dy"] = Json::num(local_in.dy);
                    if (ax != 0.0f || ay != 0.0f) {
                        j.o["ax"] = Json::num(ax);
                        j.o["ay"] = Json::num(ay);
                    }
                    j.o["atk"] = Json::boolean(local_in.attack);
                    j.o["pot"] = Json::boolean(pending_pot);
                    if (pending_door) j.o["door"] = Json::boolean(true);
                    pending_pot = false;
                    pending_door = false;
                    queue_msg(server, "IN " + j.dump());
                    flush_tx(server);
                }

                // Framerate-independent guest interpolation & client-side movement prediction (smooth at 60–4000+ FPS)
                if (smooth_on && dt > 0.0f) {
                    float sdt = std::clamp(dt, 0.0f, 0.05f);
                    sm_time_s += (double)sdt;
                    double t_err = (double)sm_server_time_s - sm_time_s;
                    if (std::fabs(t_err) > 0.75) sm_time_s = (double)sm_server_time_s;
                    else sm_time_s += t_err * (1.0 - std::exp(-6.0 * (double)sdt));
                    w.time_s = (float)sm_time_s;

                    float k_rem = 1.0f - std::exp(-24.0f * sdt);
                    if (sm_hero.set) {
                        if (std::hypot(sm_hero.x - w.hero.x, sm_hero.y - w.hero.y) > 3.5f) {
                            w.hero.x = sm_hero.x; w.hero.y = sm_hero.y;
                        } else {
                            w.hero.x += (sm_hero.x - w.hero.x) * k_rem;
                            w.hero.y += (sm_hero.y - w.hero.y) * k_rem;
                        }
                    }
                    for (Enemy& e : w.enemies) {
                        auto it = sm_enemies.find(e.id);
                        if (it == sm_enemies.end() || !it->second.set) continue;
                        if (std::hypot(it->second.x - e.x, it->second.y - e.y) > 3.5f) {
                            e.x = it->second.x; e.y = it->second.y;
                        } else {
                            e.x += (it->second.x - e.x) * k_rem;
                            e.y += (it->second.y - e.y) * k_rem;
                        }
                    }
                    for (PartyHero& ph : w.party) {
                        auto it = sm_party.find(ph.pid);
                        if (ph.pid == local_pid && ph.alive) {
                            V2 mv{local_in.dx, local_in.dy};
                            bool moving = mv.len() > 0.01f;
                            if (mv.len() > 1.0f) mv = mv.norm();
                            if (moving) {
                                w.move_body(ph.x, ph.y, mv.x * ph.spd * sdt, mv.y * ph.spd * sdt);
                                if (ax == 0.0f && ay == 0.0f) { ph.fx = mv.x; ph.fy = mv.y; }
                            }
                            if (ax != 0.0f || ay != 0.0f) { ph.fx = ax; ph.fy = ay; }
                            if (it != sm_party.end() && it->second.set) {
                                float tx = it->second.x, ty = it->second.y;
                                if (moving) {
                                    float lead = std::clamp((server.rtt_ms > 0 ? (float)server.rtt_ms * 0.0005f : 0.02f) + NET_SYNC_INTERVAL * 0.5f, 0.0f, 0.12f);
                                    w.move_body(tx, ty, mv.x * ph.spd * lead, mv.y * ph.spd * lead);
                                }
                                float err = std::hypot(tx - ph.x, ty - ph.y);
                                if (err > 2.5f) {
                                    ph.x = it->second.x; ph.y = it->second.y;
                                } else {
                                    float k_self = 1.0f - std::exp(-(moving ? 8.0f : 22.0f) * sdt);
                                    float nx = ph.x + (tx - ph.x) * k_self;
                                    float ny = ph.y + (ty - ph.y) * k_self;
                                    if (w.can_stand(nx, ny)) { ph.x = nx; ph.y = ny; }
                                    else if (err > 0.4f) { ph.x = it->second.x; ph.y = it->second.y; }
                                }
                            }
                        } else if (it != sm_party.end() && it->second.set) {
                            if (std::hypot(it->second.x - ph.x, it->second.y - ph.y) > 3.5f) {
                                ph.x = it->second.x; ph.y = it->second.y;
                            } else {
                                ph.x += (it->second.x - ph.x) * k_rem;
                                ph.y += (it->second.y - ph.y) * k_rem;
                            }
                        }
                    }
                    for (Shot& s : w.shots) {
                        float nx = s.x + s.vx * sdt, ny = s.y + s.vy * sdt;
                        if (!w.map.solid((int)nx, (int)ny)) { s.x = nx; s.y = ny; }
                    }
                    for (Slash& sl : w.slashes) sl.t = std::max(0.0f, sl.t - sdt);
                    for (Ping& g : w.pings) g.t = std::max(0.0f, g.t - sdt);
                    w.refresh_visibility();
                }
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
