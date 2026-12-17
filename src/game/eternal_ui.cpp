#include "eternal_ui.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {
const Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_HOVER{51, 41, 31, 250}, UI_LINE{82, 69, 51, 255};
const Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255};
const Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
const Color EMBER_COL{255, 165, 65, 255};

void txt(float x, float y, const std::string& s, int sz, Color c, float w = -1, int al = 0) {
    int tw = MeasureText(s.c_str(), sz);
    float tx = (w > 0 && al == 1) ? x + (w - (float)tw) * 0.5f : (w > 0 && al == 2) ? x + w - (float)tw : x;
    DrawText(s.c_str(), (int)tx, (int)y, sz, c);
}
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
void box(Rectangle r, Color bg, Color line, float rad = 5, float bw = 1) {
    float k = std::min(1.0f, rad * 2.0f / std::max(1.0f, std::min(r.width, r.height)));
    if (bg.a) DrawRectangleRounded(r, k, 4, bg);
    if (line.a) DrawRectangleRoundedLinesEx(r, k, 4, bw, line);
}
} // namespace

bool draw_eternal_screen(EternalTree& et, EternalUI& ui, int sw, int sh, bool& changed) {
    // Collect root + selected branch nodes
    std::vector<const EtNodeDef*> list;
    if (const EtNodeDef* rt = et_find("root")) list.push_back(rt);
    for (const EtNodeDef& n : et_nodes())
        if (n.branch == ui.branch) list.push_back(&n);

    if (IsKeyPressed(KEY_ESCAPE)) return false;
    for (int k = 0; k < ET_BRANCH_N; k++)
        if (IsKeyPressed(KEY_ONE + k)) { ui.branch = k; ui.sel = 0; }
    if (IsKeyPressed(KEY_LEFT)) { ui.branch = (ui.branch + ET_BRANCH_N - 1) % ET_BRANCH_N; ui.sel = 0; }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_TAB)) { ui.branch = (ui.branch + 1) % ET_BRANCH_N; ui.sel = 0; }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) ui.sel = std::max(0, ui.sel - 1);
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) ui.sel = std::min((int)list.size() - 1, ui.sel + 1);
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) && ui.sel >= 0 && ui.sel < (int)list.size()) {
        if (et.buy(list[(size_t)ui.sel]->id)) changed = true;
    }

    constexpr float W = 780.0f, H = 560.0f;
    Rectangle r{(float)sw * 0.5f - W * 0.5f, (float)sh * 0.5f - H * 0.5f, W, H};
    box(r, UI_BG, EMBER_COL, 6, 2);
    txt(r.x + 18, r.y + 14, "ETERNAL TALENTS", 22, EMBER_COL);

    char hdr[128];
    std::snprintf(hdr, sizeof hdr, "Soul Embers: %d   |   Spent: %d", et.embers, et.spent());
    txt(r.x, r.y + 18, hdr, 14, UI_GOLD, W - 18, 2);

    // 6 branch tabs
    float tw = (W - 36.0f - 5 * 6.0f) / (float)ET_BRANCH_N;
    for (int b = 0; b < ET_BRANCH_N; b++) {
        const EtBranchDef& bd = ET_BRANCHES[b];
        Color col{bd.r, bd.g, bd.b, 255};
        Rectangle tb{r.x + 18 + (float)b * (tw + 6.0f), r.y + 48, tw, 36};
        bool active = (ui.branch == b);
        box(tb, (active || hovered(tb)) ? UI_HOVER : UI_CARD, active ? col : UI_LINE, 4, active ? 2.0f : 1.0f);
        if (clicked(tb)) { ui.branch = b; ui.sel = 0; }
        txt(tb.x, tb.y + 6, bd.name, 12, col, tw, 1);
        txt(tb.x, tb.y + 21, std::to_string(b + 1), 10, UI_DIM, tw, 1);
    }

    // 2-column grid of nodes for this branch
    const EtBranchDef& cur_b = ET_BRANCHES[ui.branch];
    Color bcol{cur_b.r, cur_b.g, cur_b.b, 255};
    float gx = r.x + 18, gy = r.y + 94;
    int half = ((int)list.size() + 1) / 2;
    float cw = (W - 46.0f) * 0.5f, ch = 54.0f;
    for (size_t i = 0; i < list.size(); i++) {
        const EtNodeDef& n = *list[i];
        int col_i = (int)i / half, row_i = (int)i % half;
        Rectangle nr{gx + (float)col_i * (cw + 10.0f), gy + (float)row_i * (ch + 4.0f), cw, ch};
        int rk = et.rank(n.id);
        bool unl = et.unlocked(n.id), can = et.can_buy(n.id), maxed = rk >= n.max_r;
        Color nc = n.tier == 0 ? EMBER_COL : bcol;
        bool hov = hovered(nr) || (int)i == ui.sel;
        if (hovered(nr)) ui.sel = (int)i;
        box(nr, hov ? UI_HOVER : UI_CARD, maxed ? UI_GOLD : (can ? nc : UI_LINE), 4, (hov || maxed) ? 2.0f : 1.0f);
        if (clicked(nr) && et.buy(n.id)) changed = true;

        char title[96];
        std::snprintf(title, sizeof title, "T%d  %s", n.tier, n.name);
        txt(nr.x + 10, nr.y + 6, title, 13, (rk > 0 || unl) ? nc : UI_DIM);
        char rstr[32];
        if (maxed) std::snprintf(rstr, sizeof rstr, "MAX (%d/%d)", rk, n.max_r);
        else std::snprintf(rstr, sizeof rstr, "%d/%d  (%dE)", rk, n.max_r, n.cost);
        txt(nr.x, nr.y + 6, rstr, 11, maxed ? UI_GOLD : (can ? UI_GREEN : UI_DIM), cw - 10, 2);

        std::string fx = et_fx_text(n, rk);
        txt(nr.x + 10, nr.y + 24, fx, 11, rk > 0 ? UI_TEXT : UI_DIM);
        if (!unl && !maxed) {
            int gate = et_gate(n.tier);
            std::string why = (et.spent() < gate) ? ("Needs " + std::to_string(gate) + " Embers spent")
                            : (n.mutex && *n.mutex && et.rank(n.mutex) > 0) ? "Other keystone chosen"
                            : "Unlock previous node first";
            txt(nr.x + 10, nr.y + 39, why, 10, UI_RED);
        }
    }

    Rectangle back_r{r.x + W - 140, r.y + H - 46, 122, 32};
    box(back_r, hovered(back_r) ? UI_HOVER : UI_CARD, UI_RED, 4, 1);
    txt(back_r.x, back_r.y + 9, "ESC  Back", 13, UI_RED, back_r.width, 1);
    if (clicked(back_r)) return false;

    txt(r.x + 18, r.y + H - 36, "Keys 1-6 branches  |  Click or Enter to buy  |  Permanent across all runs", 11, UI_DIM);
    return true;
}
