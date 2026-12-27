// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See update7.h. port: updater.gd (valid_manifest, _check_finished) and boot.gd (tries, bad pack).
#include "update7.h"
#include "json.h"

#include <cstdlib>

bool update_safe_name(const std::string& s) {
    if (s.empty() || s.size() > 120) return false;
    if (s.find('/') != std::string::npos || s.find('\\') != std::string::npos || s.find("..") != std::string::npos) return false;
    for (unsigned char c : s)
        if (c < 32 || c == ':') return false;
    return true;
}

bool update_is_sha(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    return true;
}

static bool is_version(const std::string& v) {
    if (v.empty() || v.size() > 20) return false;
    bool digit = false;
    for (char c : v) {
        if (c >= '0' && c <= '9') digit = true;
        else if (c == '.' && digit) digit = false;
        else return false;
    }
    return digit;
}

bool parse_manifest7(const std::string& text, Manifest7& out) {
    Json root;
    if (!Json::parse(text, root) || root.type != Json::OBJ) return false;
    Manifest7 m;
    const Json* v = root.get("version");
    if (!v || v->type != Json::STR || !is_version(v->s)) return false;
    m.version = v->s;
    if (const Json* d = root.get("date"); d && d->type == Json::STR) m.date = d->s;
    if (const Json* n = root.get("notes"); n && n->type == Json::ARR)
        for (const Json& e : n->a)
            if (e.type == Json::STR) m.notes.push_back(e.s);
    const Json* f = root.get("files");
    if (!f || f->type != Json::OBJ || f->o.empty()) return false;
    for (const auto& [plat, e] : f->o) {
        if (e.type != Json::OBJ) return false;
        const Json* name = e.get("file");
        const Json* sha = e.get("sha256");
        const Json* size = e.get("size");
        if (!name || name->type != Json::STR || !update_safe_name(name->s)) return false;
        if (!sha || sha->type != Json::STR || !update_is_sha(sha->s)) return false;
        UpdFile uf;
        uf.file = name->s;
        uf.sha256 = sha->s;
        if (size && size->type == Json::NUM && size->n > 0) uf.size = (long long)size->n;
        m.files[plat] = uf;
    }
    out = m;
    return true;
}

std::string manifest7_json(const Manifest7& m) {
    Json root = Json::object();
    root.o["version"] = Json::str(m.version);
    if (!m.date.empty()) root.o["date"] = Json::str(m.date);
    Json notes = Json::array();
    for (const std::string& n : m.notes) notes.a.push_back(Json::str(n));
    root.o["notes"] = notes;
    Json files = Json::object();
    for (const auto& [plat, f] : m.files) {
        Json e = Json::object();
        e.o["file"] = Json::str(f.file);
        e.o["sha256"] = Json::str(f.sha256);
        e.o["size"] = Json::num((double)f.size);
        files.o[plat] = e;
    }
    root.o["files"] = files;
    return root.dump();
}

const char* update_platform() {
#if defined(_WIN32)
    return sizeof(void*) == 8 ? "windows" : "windows32";
#else
    return sizeof(void*) == 8 ? "linux" : "linux32";
#endif
}

std::vector<UpdateMirror> update_mirrors() {
    if (const char* env = std::getenv("MICRORPG_UPDATE_URL"); env && *env) {
        std::string u(env);
        if (u.back() != '/') u += '/';
        return {{"test server", u, u}};
    }
    return {
        {"GitHub", "https://raw.githubusercontent.com/Kxinha/MicroRPG/main/", ""},
        {"GitLab", "https://gitlab.com/kxinha/MicroRPG/-/raw/main/", ""},
    };
}

bool update_blocks_play(UpdState s) {
    return s == UpdState::Checking || s == UpdState::Needed || s == UpdState::Downloading ||
           s == UpdState::Installing || s == UpdState::Restarting || s == UpdState::Failed;
}

UpdDecision update_decide(const std::vector<MirrorAnswer>& answers, const std::vector<std::string>& mirror_names,
                          bool has_pending, const Manifest7& pending, const std::string& running, const std::string& bad) {
    UpdDecision d;
    int best = -1;
    std::string errors;
    for (size_t i = 0; i < answers.size(); i++) {
        if (answers[i].ok) {
            if (best < 0 || version_cmp(answers[i].m.version, answers[(size_t)best].m.version) > 0) best = (int)i;
        } else {
            if (!errors.empty()) errors += ", ";
            errors += (i < mirror_names.size() ? mirror_names[i] : "mirror") + ": " + answers[i].error;
        }
    }
    // a verified requirement stays across restarts and stale or offline mirrors
    bool use_cache = has_pending && (best < 0 || version_cmp(pending.version, answers[(size_t)best].m.version) > 0);
    if (use_cache && version_cmp(pending.version, running) > 0) {
        d.m = pending;
        d.source = -1;
    } else if (best >= 0) {
        d.m = answers[(size_t)best].m;
        d.source = best;
        use_cache = false;
    } else {
        d.state = UpdState::Offline;
        d.note = "Could not check for updates (" + errors + ").";
        return d;
    }
    if (version_cmp(d.m.version, running) > 0) {
        d.state = UpdState::Needed;
        if (!d.m.files.count(update_platform())) {
            d.state = UpdState::Failed;
            d.error = "MicroRPG " + d.m.version + " has no file for this PC (" + update_platform() + ") yet. Try again later.";
        } else if (d.m.version == bad) {
            d.state = UpdState::Failed;
            d.error = "This update failed to start three times. Try the installation again, or wait for a newer version.";
        }
    } else {
        d.state = UpdState::Current;
    }
    d.remember = update_blocks_play(d.state) && !use_cache;
    d.forget = d.state == UpdState::Current && has_pending;
    return d;
}

bool boot_state_parse(const std::string& text, BootState& out) {
    Json root;
    if (!Json::parse(text, root) || root.type != Json::OBJ) return false;
    BootState b;
    if (const Json* v = root.get("version"); v && v->type == Json::STR && is_version(v->s)) b.version = v->s;
    if (const Json* t = root.get("tries"); t && t->type == Json::NUM) b.tries = (int)t->n;
    if (const Json* x = root.get("bad"); x && x->type == Json::STR) b.bad = x->s;
    out = b;
    return true;
}

std::string boot_state_json(const BootState& b) {
    Json root = Json::object();
    root.o["version"] = Json::str(b.version);
    root.o["tries"] = Json::num(b.tries);
    root.o["bad"] = Json::str(b.bad);
    return root.dump();
}

std::string boot_pick(BootState& b, const std::string& own, bool update_exe_exists) {
    if (b.version.empty() || !update_exe_exists || version_cmp(b.version, own) <= 0 || b.version == b.bad) return "";
    if (b.tries >= BOOT_MAX_TRIES) { // it never reached the menu: back to the installed game
        b.bad = b.version;
        b.tries = 0;
        return "";
    }
    b.tries++;
    return b.version;
}
