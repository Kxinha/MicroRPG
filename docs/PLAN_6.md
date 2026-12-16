# MicroRPG 6.x: the build freedom plan

From a list of suggestions (2026-12-16): more weapons, damage types, armor weights, a shop in the
trials, stamina, dual wield, staffs and scrolls, one shared attribute tree for every class, enemy
damage types, a limit on how many enemies one blow hits. Done in phases, each one a code update.

| Phase | Version | What | State |
|---|---|---|---|
| 1 Arsenal | 6.0.0 | 8 new weapons (Battle Axe, Maul, Poleaxe, Halberd, Mace, Knuckles, Short Sword, Throwing Knives), slash / pierce / blunt with bleeding, open armor, slow and stun (arms.gd), weapons + body armor + helmets + shields open to every class, armor weight light / medium / heavy | done |
| 2 Market | 6.1.0 | a hall of 20 pedestals west of every sanctuary (floors 10, 20, 30...), rows melee / ranged / magic / jewels, floor quality, price +-30%, every hero buys their own copy once (market.gd). Spell scrolls join the magic row in phase 6 | done |
| 3 Stamina | 6.2.0 | stamina bar (stamina.gd) over dash and potion, tap Dash to dash (33 of 100), hold Dash to run 30% faster (18 per second, winded when empty), attacks never use it, light armor refills it faster, heavy slower; dash cooldown 1.4 to 0.8 s. Drop a bag piece (B) or any amount of gold (N) as a gift anyone can take, back to the giver at the stairs (loot.gd gift_*) | done |
| 4 Dual wield | 6.3.0 | a melee weapon in the off hand (bag H, world.equip_off, dual.gd): every attack swings both, trails cross, waits for the slower weapon, off blow 45% with its own types, power and stats. Two handed in one hand: 15% slower each, main blow -25%, off blow -35%, all gone at 20 Might (Strength in phase 5). Mirrored sprite in the doll ("~" layer) | done |
| 5 Attributes | 6.4.0 | Strength, Combat Agility, Dexterity, Resilience, Precision, Agility, Intelligence with sub skills, replacing the four talents (saves convert the points). Dual.strength reads t_might now: point it at Strength | next |
| 6 Magic | 6.5.0 | staffs with 3 innate spells, spell scrolls that teach for good, equip / unequip spells, schools (fire, ice, lightning, poison, necro, demonic, divine) with summons, aggro skill | |
| 7 Enemy types | 6.6.0 | enemies deal slash / pierce / blunt / fire / ice / poison / necrotic with effects on heroes; physical vs magic resistance rolled on armor | |
| 8 Multihit | 6.7.0 | a blow hits a limited number of enemies, Cleave and magic pierce raise it (needs care: hordes) | |

Balance rules for every phase: costs grow with power, every sub skill has a cap, gains shrink at high
ranks, every weapon / armor choice has a drawback, enemies follow the heroes' new strength.
