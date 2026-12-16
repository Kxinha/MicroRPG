extends RefCounted
# 6.2.0 Stamina: one bar that only the feet use. The dash costs a piece of it, holding the Dash key runs
# and drains it. Attacks and spells never touch it. It refills a moment after the last step that used it.
# Light armor refills it faster, heavy armor slower (Arms.WEIGHT_FX "st").
# Running ends when the bar is empty and the hero is winded until it is back to WINDED.

const MAX := 100.0
const REGEN := 30.0      ## per second
const DELAY := 0.4       ## seconds after the last use before it refills
const DASH_COST := 33.0  ## three dashes in a row from a full bar
const DASH_CD := 0.8     ## base dash cooldown, was 1.4 before stamina
const RUN_COST := 18.0   ## per second
const RUN_MULT := 1.3    ## running speed
const RUN_HOLD := 0.22   ## the Dash key held this long turns into running
const WINDED := 30.0
const COL := Color(0.55, 0.95, 0.4)
const Attrs := preload("res://attrs.gd") # Agility makes the feet cheaper and faster (6.4.0)

## Stamina of one dash, less with Light Step
static func dash_cost(p: Dictionary) -> float:
	return DASH_COST * Attrs.cut(p, "dashst")

static func max_of(_p: Dictionary) -> float:
	return MAX

static func of(p: Dictionary) -> float:
	return float(p.get("sta", MAX))

static func can_dash(p: Dictionary) -> bool:
	return of(p) >= dash_cost(p)

## Takes the dash cost. False (and a NO STAMINA float now and then) when the bar is too low.
static func pay_dash(w, p: Dictionary) -> bool:
	if not can_dash(p):
		if w.time_s - float(p.get("sta_msg", -9.0)) > 1.2:
			p["sta_msg"] = w.time_s
			w._spawn_float(p["x"], p["y"] - 0.6, "NO STAMINA", "err")
		return false
	p["sta"] = of(p) - dash_cost(p)
	p["sta_t"] = DELAY
	return true

## True while the hero runs this tick: Dash key held, feet moving, not attacking, breath left
static func running(w, p: Dictionary) -> bool:
	if not bool(p.get("run", false)) or bool(p.get("winded", false)): return false
	if w.Curses.no_dash(w) or float(p.get("dash_t", 0.0)) > 0.0 or float(p.get("chan_t", 0.0)) > 0.0: return false
	if bool(p.get("atk_h", false)): return false
	return Vector2(p["ix"], p["iy"]).length_squared() > 0.04 and of(p) > 0.0

## Every player tick, after the input and before the move. Returns the speed multiplier.
static func tick(w, p: Dictionary, dt: float, arms_st: float) -> float:
	var mx := max_of(p)
	var st := of(p)
	var mult := 1.0
	if running(w, p):
		st = maxf(0.0, st - RUN_COST * Attrs.cut(p, "runst") * dt)
		p["sta_t"] = DELAY
		mult = RUN_MULT * Attrs.mult(p, "run")
		if st <= 0.0:
			p["winded"] = true
			w._spawn_float(p["x"], p["y"] - 0.6, "WINDED", "err")
	else:
		var wait := float(p.get("sta_t", 0.0))
		if wait > 0.0: p["sta_t"] = maxf(0.0, wait - dt)
		elif st < mx: st = minf(mx, st + REGEN * (1.0 + arms_st / 100.0) * dt)
	if bool(p.get("winded", false)) and st >= WINDED: p["winded"] = false
	p["sta"] = snappedf(st, 0.1)
	return mult
