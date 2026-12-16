extends RefCounted
# 6.3.0 Dual wield: a melee weapon in the off hand. Every attack swings both, two trails that cross.
# The attack waits for the slower of the two. The off hand blow hits for OFF_POWER of its weapon, with
# its own damage types, its own power and its own bonus stats.
# A two handed weapon (Arms.TWO_HANDED) held in one hand is clumsy: the attack is slower and its blow
# weaker. Strength takes the penalty away: Heavy Handling all of it at 10 ranks, Dual Wield half of it.
# Shields keep working as before; the off hand holds one or the other.
const Arms := preload("res://arms.gd")

const OFF_POWER := 0.45   ## the off hand blow, part of what its weapon would hit in the main hand
const HEAVY_CD := 0.15    ## slower attack per two handed weapon held in one hand, with no Strength
const HEAVY_MAIN := 0.25  ## weaker main blow when the main weapon is two handed
const HEAVY_OFF := 0.35   ## weaker off hand blow when the off hand weapon is two handed
const STR_FULL := 20      ## Strength that removes every penalty: 2 per Heavy Handling rank, 1 per Dual Wield rank
const Attrs := preload("res://attrs.gd")
const COL := Color(0.95, 0.75, 0.45)

## The weapon in the off hand, {} when it holds a shield, a quiver or nothing
static func off_weapon(p: Dictionary) -> Dictionary:
	var it: Dictionary = p.get("gear", {}).get("off", {})
	return it if it.has("wt") and str(it.get("slot", "")) == "weapon" else {}

## Can this piece go to the off hand? Melee weapons only
static func fits_off(w, it: Dictionary) -> bool:
	if not it.has("wt") or str(it.get("slot", "")) != "weapon": return false
	var wd: Dictionary = w.WEAPONS.get(str(it["wt"]), {})
	return not wd.is_empty() and not bool(wd.get("ranged", false))

## Both hands swing: a melee weapon in each
static func active(w, p: Dictionary) -> bool:
	var ow := off_weapon(p)
	if ow.is_empty(): return false
	return fits_off(w, ow) and not bool(w.WEAPONS[w.weapon_type(p)]["ranged"])

static func strength(p: Dictionary) -> int:
	return Attrs.rank(p, "heavy") * 2 + Attrs.rank(p, "dual")

## 1 with no Strength, 0 at STR_FULL ranks
static func clumsy(p: Dictionary) -> float:
	return clampf(1.0 - float(strength(p)) / STR_FULL, 0.0, 1.0)

static func heavy_main(w, p: Dictionary) -> bool:
	return active(w, p) and w.weapon_type(p) in Arms.TWO_HANDED

static func heavy_off(w, p: Dictionary) -> bool:
	return active(w, p) and str(off_weapon(p)["wt"]) in Arms.TWO_HANDED

## Cooldown of a two handed swing: the slower weapon, slower still for heavy ones in one hand
static func cd_mult(w, p: Dictionary) -> float:
	if not active(w, p): return 1.0
	var main_cd := float(w.WEAPONS[w.weapon_type(p)]["cd"])
	var off_cd := float(w.WEAPONS[str(off_weapon(p)["wt"])]["cd"])
	var n := (1 if heavy_main(w, p) else 0) + (1 if heavy_off(w, p) else 0)
	return maxf(main_cd, off_cd) / main_cd * (1.0 + HEAVY_CD * n * clumsy(p))

static func main_mult(w, p: Dictionary) -> float:
	return 1.0 - HEAVY_MAIN * clumsy(p) if heavy_main(w, p) else 1.0

static func off_mult(w, p: Dictionary) -> float:
	if not active(w, p): return 0.0
	var wd: Dictionary = w.WEAPONS[str(off_weapon(p)["wt"])]
	return float(wd["mult"]) * OFF_POWER * Attrs.mult(p, "dual") * (1.0 - HEAVY_OFF * clumsy(p) if heavy_off(w, p) else 1.0)

## The words for the bag and the catalog
static func text(w, p: Dictionary) -> String:
	if off_weapon(p).is_empty(): return ""
	if not active(w, p): return "Off hand weapon waits for a melee weapon in the main hand"
	var s := "Both hands swing, the off hand hits for %d%%" % int(round(off_mult(w, p) / float(w.WEAPONS[str(off_weapon(p)["wt"])]["mult"]) * 100.0))
	if (heavy_main(w, p) or heavy_off(w, p)) and clumsy(p) > 0.0:
		s += ". Two handed in one hand: slower, weaker (Strength %d of %d removes it)" % [strength(p), STR_FULL]
	return s
