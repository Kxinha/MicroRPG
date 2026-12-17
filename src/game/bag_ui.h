// The inventory screen (I). port: bag.gd, without the forge, gems, aspects and sets (not ported yet).
// Worn pieces around the hero with the stat sheet, the bag as a 5 x 4 grid with pages, and the
// detail of the selected piece with what changes if you wear it. Every action is a World call.
#pragma once
#include "render.h"

struct BagUI {
    int sel = 0;        // < 100 a bag cell, 100 + slot a worn piece
    int page = 0;
    int act = 0;        // what the mouse asked this frame (BagAct), done by bag_apply
    double last_click = 0;
    int last_sel = -1;
};
enum BagAct {
    B_NONE, B_EQUIP, B_SELL, B_LOCK, B_SORT, B_JUNK, B_ALL, B_AEQ, B_SFL, B_SWP,
    B_UPGRADE, B_REFORGE, B_DRILL, B_EXTRACT, B_SOCKET, B_FUSE, B_IMPRINT, B_ATTUNE, B_VOID, B_OFFHAND, B_GIFT_GOLD, B_GIFT_ITEM
};

void draw_bag_screen(const World& w, const Art& art, BagUI& ui, int sw, int sh);
// keys of bag.gd plus what the mouse asked; false when the bag closes (Esc or I)
bool bag_keys(World& w, BagUI& ui);
