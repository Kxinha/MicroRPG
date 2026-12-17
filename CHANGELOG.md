# Changelog

Full releases include platform downloads. Subsequent code updates can ship through the in-game menu.

## 6.8.0 (2026-12-17)
- Runs on far more PCs: the Linux version now starts on any 64 bit processor (Core 2, Athlon II, Atom), and on video cards without OpenGL 3.3 it starts again with software drawing by itself
- Updates and the music now download on a freshly installed Windows too. The game carries Mozilla's list of trusted certificates and uses it when Windows does not know the one of GitHub or GitLab yet
- The window opens at a size that fits your screen and comes back where you left it. F11 or Alt+Enter switch full screen, also in Options
- Graphics AUTO starts on Low when there is no real video card (Windows Basic Render Driver, Mesa llvmpipe) and remembers a video card that ran too slow
- Faster drawing on weak PCs: monsters, shots, damage numbers and the HUD reach the video card in far fewer batches (a Void floor went from 779 to 339 draw calls a frame)
- On narrow screens (4:3, 5:4, 16:10 and the window) the staff spells sit over the potion, so the mana globe no longer slides under the side buttons
- Built in benchmark: start the game with -- --bench to measure your PC (four fixed scenes, nothing is saved)
- Fixed: the ENTER key was cut on the first screen, and a rare Invalid polygon data error from the life globe near death

## 6.7.0 (2026-12-16)
- Multihit: a normal melee blow hits the nearest 3 enemies
- New Strength skill Cleave: one more enemy per 2 ranks, up to 8
- Abilities, ultimates and spells still hit every enemy; the bag shows how many foes a blow hits

## 6.6.0 (2026-12-16)
- Monsters strike with damage types: slash bleeds, pierce breaks your armor, blunt dazes, fire burns, ice chills, storm drains mana, poison poisons, necrotic halves your healing. A potion cures it all
- Body armor and helmets roll Physical, Magic or Balanced resistance (robes lean magic, plate physical). TAB shows your total Physical and Magic Resist
- Monsters are weak or hard against your weapon types and spell schools, 25% either way. Point at one to see what it hits with and what it fears

## 6.5.0 (2026-12-16)
- Magic schools: Fire, Ice, Storm, Poison, Necro, Demonic and Divine, 4 spells each (bolt, nova, zone or chain, summon). Learn them with the new Schools attribute (ranks 1, 4, 7, 10) or with scrolls
- Spellbook page (T): put any known spell on keys 1 to 5, give a key back to its class spell or leave it empty. Staffs, wands and scepters carry 3 spells of one school on keys 6, 7, 8, 20% stronger
- Scrolls drop from bosses, elites and chests and the Market sells two; a scroll you already know stays on the floor for your friends

## 6.4.0 (2026-12-16)
- Attributes: Strength, Combat Agility, Dexterity, Resilience, Precision, Agility and Intelligence, 35 sub skills of 10 ranks on the T screen
- Spells can crit now, bolts can fire twice or pierce, evasion depends on armor, physical and magic resist, threat for tanks
- The four old talents are gone: saved heroes get every point back to spend again

## 6.3.0 (2026-12-16)
- Dual wield: any melee weapon of the bag can go in the off hand (the Off hand button, or H). Every attack then swings both weapons, two trails that cross, and waits for the slower of the two. Shields still go there too, the off hand holds one or the other
- The off hand blow hits for 45% of its weapon, with its own slash, pierce or blunt effects, its own power and its own bonus stats. Two daggers, a sword and an axe, a mace and a short sword: any pair works, and the bag shows the damage per second of both
- Two handed weapons (Claymore, Maul, Battle Axe, Poleaxe, Halberd, Spear, Scythe) can be held in one hand, but clumsy: 15% slower each and weaker blows. The Might talent takes that away, all of it at 20 ranks

## 6.2.0 (2026-12-16)
- Stamina: a green bar over the dash and potion slots. Tap Dash to dash, it costs a third of the bar, so three dashes in a row and then a short breath. The dash cooldown went from 1.4 to 0.8 seconds
- Hold Dash to run 30% faster. Running drains the bar, and an empty bar leaves you winded until it refills a little. You run only while not attacking, and attacks and spells never use stamina. Light armor refills it faster, heavy armor slower
- Gifts: in the inventory, Drop (B) puts a piece of the bag on the floor and Drop gold (N) any amount you type. A green ring marks it with your name and any hero can take it by walking over it. You can take it back after 3 seconds, and a gift nobody took comes back to you at the stairs

## 6.1.0 (2026-12-16)
- The Market: every sanctuary (floors 10, 20, 30 and on) now starts in a hall of 20 pedestals with gear for sale. Four rows so everyone finds something: blades and plate, bows and leather, staffs and robes, and jewels (ring, amulet, talisman, cloak, boots)
- Nothing in the Market is Common, and it gets better the deeper you go. Prices follow the floor and the rarity and change up to 30% from one sanctuary to the next. Stand on a pedestal to see the piece, its damage types or armor weight, its power and whether it beats what you wear. The door key buys it
- In multiplayer every hero buys their own copy of each pedestal, once. What a friend buys stays there for you, so nobody fights over the same piece

## 6.0.0 (2026-12-16)
- Arsenal: eight new weapons. Battle Axe, Maul, Poleaxe, Halberd, Mace, Knuckles, Short Sword and Throwing Knives, each with its own reach and speed: long weapons reach far and swing slow, short ones hit very fast. The Sword is now called Longsword, the Bow Light Bow and the Greatsword Claymore
- Every weapon cuts, pierces or crushes. Slash makes enemies bleed, Pierce opens their armor so they take 15% more damage from everyone (spells too), Blunt slows them and sometimes stuns (bosses only slow). The inventory shows the types of every weapon
- Any class can now use any weapon, body armor, helmet and shield. A mage in plate with a halberd is fine. Your class still finds its own gear more often, and pieces made for one class (Quiver, Tome, Spirit Rune, Phylactery, Holy Relic) stay with it
- Armor weight: Robe and Hat are Light (dodge, speed, faster dash), Leather and Hood are Medium (some life, dodge and armor), Plate and Helm are Heavy (much more life, 8% less damage taken, slower). The body counts two thirds, the head one third
- New Legendary powers for the new weapons: Rend, Earthshaker, Sunder, Sweep, Crushing, Combo, Duelist and Fan

## 5.25.0 (2026-12-16)
- Crowded multiplayer floors no longer freeze. With the Horde and the Splitter every blow made a damage number that searched the whole screen for a free line, which froze the host for up to 1.7 seconds even on a fast PC. Blows on the same monster now add up into one growing number, and at most 160 numbers stay on screen
- Monster gold of one hero that falls on a tile where that hero already has a pile joins that pile, same gold, picked up the same way. A Horde with the Splitter used to leave thousands of piles that every hero checked every tick and the host sent to every friend
- Smaller packets for friends, shots travel only near a hero and carry only their look and sound. On the host spells find their monster at once and walls are read from a quick map, so big fights cost much less
- If the host PC still cannot keep up, the fight runs a little slower for a moment instead of freezing. No rule or mechanic changed

## 5.24.0 (2026-12-16)
- Damage classes overhaul. Rogue, Mage, Ranger and Summoner now leave burning ground and poison clouds behind, and burn and poison grow with your attack (they were a tiny flat number before)
- Mage: Blink is gone, Flame Wave lays a line of fire that burns for 6 s. Meteor leaves a crater that burns for 10 s. Meteor Shower sets the ground on fire. Shatter now gives +50% and the Mage gets mana back much faster
- Rogue: Smoke Bomb leaves a poison cloud, Fan of Knives throws 16 poisoned knives, Backstab gives +35% on poisoned enemies, Death Mark makes the target bleed and bursts on all around if it dies
- Ranger: Snare Trap blows up and holds every enemy near, Rain of Arrows lasts 5 s, Explosive Arrow sets the ground on fire, Call of the Wild brings three wolves, Arrow Storm ends in a rain of arrows
- Summoner: the demon is huge, has twice the life and twice the damage, and roars every 5 s so the monsters around attack it instead of you. Bone Shield bones also spin around you and cut enemies
- Empowers: ranks 4, 7 and 10 of every ability let you pick Fierce (+30% damage), Wide (+30% area), Lasting (+40% time), Quick (25% less wait) or Thrifty (35% less cost), picking again stacks. A violet star on the action bar shows a pick waiting (T)
- Every ability rank is stronger: +12% power, +5% area, +6% time, 3.5% less wait and now 3% less cost each

## 5.23.0 (2026-12-15)
- Volume bars you drive with the mouse in Options and in the pause menu: click or drag the Music and Sounds bars, or turn the wheel over them, 5% a step. Left and right in Options also move 5%, the N and B keys still jump 20

## 5.22.0 (2026-12-15)
- Full bag rules in the Inventory, nothing is sold by surprise anymore. With both switches off a full bag leaves new loot on the floor and BAG FULL shows. Sell when full sells the new piece for gold. Swap the worst takes a piece that beats the weakest piece of the bag and sells that one, and with Auto a better piece is worn at once. Locked pieces and pieces with gems are never sold. The pet follows the same rules, and a Legendary it saves at the stairs lands at your feet on the next floor. Mouse over loot shows a green arrow when it beats the weakest piece of your bag

## 5.21.0 (2026-12-15)
- Two dark wishes at the bottom corners of every Hard and Endless sanctuary from floor 10. Death Wish and Lifeless Void bring three Deathbound bosses to every floor until the next sanctuary, and their blows ignore armor, dodge and block, only spell buffs still shield you. They pay no gold or XP: each Death Wish adds 10% to the Hell chance per stretch from floor 51, each Lifeless Void adds 10% to the Void chance from floor 81, stacking for the whole run up to 95%, never certain. Binding one floods the screen red with a short scream. In multiplayer every curse and wish now goes to a party vote, Yes must outnumber No (Y and N keys)

## 5.20.2 (2026-12-15)
- Curses pay half: each curse now gives +75% gold and XP and +60% drops (was +150% and +120%), four curses +300% instead of +600%. Tribute unchanged

## 5.20.1 (2026-12-15)
- Multiplayer: big fights no longer choke the guest. Damage numbers travel once and only near heroes (were half the packet), the guest animates them smoothly, hero and projectile data compress better, so crowded fights stay at 20 updates a second

## 5.20.0 (2026-12-15)
- Return button at the top of the main menu (key E). It takes you straight back to where you were: your solo slot, the multiplayer save you host, or your friend's game, where it connects and the host hands your same hero back with no screens in between. It shows where it goes, like Slot 2, Rogue LV 41, floor 34

## 5.19.0 (2026-12-15)
- Curses got brutal and they stack. Every curse you hold gives every monster of the stretch +60% life and +40% damage, so five curses mean x4 life and x3 damage before the sigils themselves
- Tyrant: three bosses with x15 life and x25 damage. Iron: x15 life, no crits, stuns and slows last half. Fury: x9 damage and twice the bleed. Chosen: every monster is an elite with four affixes and twice the life. Haste: x2.5. Embers: 35% of your life in a wider blast. Splitter: splits three times, halves keep 60% life and 90% damage. Vengeance: +100% per death up to x20. Brittle Bones: 35% crits for x8. Horde: the slain rise after 8 seconds, 50% stronger
- Red sigils: Sloth 55% slower, Ruin leaves 30% of your gear, Gloom one tile of sight, Betrayal also gives the monsters +50% life

## 5.18.3 (2026-12-15)
- Multiplayer holds up in rooms with hundreds of monsters. On a Horde floor each update for the friend was 7.7 KB, 20 times a second, and a 1 Mbit upload choked (1.6 updates a second, 343 ms lag). Monsters now travel in a compact form, 4.6 KB on average, huge fights go 10 times a second and the glide follows the real pace. Same test now holds 92 ms with steady updates

## 5.18.2 (2026-12-15)
- VSync off really means no FPS cap now. High graphics used to stop at 60 FPS even with VSync off. With VSync on it follows your monitor, 144 Hz screens get 144. Low stays at 30 for weak PCs

## 5.18.1 (2026-12-15)
- Smooth multiplayer for the friend who joins. The host sends the game 20 times a second and the joiner drew each one as it came, so heroes, monsters, pets and the camera jumped at 20 frames a second even with a good ping and a fast PC. Now they glide to each new spot at your real frame rate

## 5.18.0 (2026-12-15)
- Deeper floors bite. Past floor 50 every monster and boss gains 4% life and 2.5% attack per floor, so floor 75 has twice the life and floor 100 three times the life and 2.25 times the attack
- Past floor 100 they keep growing, slower and without end. Floors 1 to 50 are unchanged

## 5.17.0 (2026-12-15)
- Deadly mutators. From floor 10 a floor may roll one of 16 cruel twists, same chance as before, never on boss floors, sanctuaries or the Daily
- Bloodmoon, Vengeful, Splitter, Thorns, Silence, Drought, Bleeding and Glass Cannon change how you fight, and each pays more XP, gold or drops
- Hunted sends an unseen hunter that drops a Legendary piece. Collapse crumbles the floor toward the stairs. Doom Clock brings the Reaper after 40 seconds
- Leech Floor drains whoever stands still. Mirror gives every monster a shadow twin. No Retreat opens the stairs only when all are dead. Elite Pack fills every room with elites. Pandemonium rolls two at once

## 5.16.0 (2026-12-15)
- Five sigils in every sanctuary from floor 10. Three dark Void sigils with a skull that make the monsters monstrous, two Red sigils that weaken you. Bind any of them
- Void curses. Tyrant puts two bosses on every floor with 500% more life and 1000% more damage. Horde brings ten times the monsters and the slain rise again until the stairs open. Iron gives 600% more life and no critical hits. Fury gives 400% more damage and every blow bleeds
- More Void curses. Chosen makes every monster an elite with three affixes. Haste makes them move and attack twice as fast. Embers corpses explode for 20% of your life. Splitter halves split once more. Vengeance makes every death power up the monsters nearby, up to ten times. Brittle Bones gives them 25% crits for five times the damage
- Red curses. Famine, no potions, no regen, no life steal. Gloom, two tiles of sight and no map. Sloth, 40% slower and no dash. Ruin, your gear is worth half. Betrayal, your pet, mercenaries and summons leave you
- The Reaper curse is gone. Curses pay double now, +150% gold and XP and +120% drops each, the Tribute gives two boss pieces per curse, one Soul Ember from two curses and two for all five

## 5.15.0 (2026-12-15)
- Cleaner screen. A sharper font with bigger letters, far fewer messages, no more shouting or popups like PET BROUGHT IT
- Floor rules as icons under the floor title. Curses, mutator, pact, event, contract, nemesis, Hell, Void and the Reaper, hover one to read it
- Curses are brutal now. Ten sigils from floor 10, bind one, two or all three, each holds until the next sanctuary. Tyrant gives bosses 300% more life and damage, Horde brings ten times the monsters
- Surviving them pays a Tribute in the next sanctuary, a boss piece and gold per curse and a Soul Ember for all three. The old mild curses of a saved run are lifted
- Curse animations. Sigils turn and glow, binding one shakes the screen and sends its glyph to the icon row
- Buffs on the left, ailments on the right in red with their name, each with a sweep of the time left
- Hero names stay hidden, hover a hero or hold the info key to read it
- Nobody starts with the Bat Familiar any more. Buy it at the perch of a sanctuary, 18,000 gold on floor 20
- Mercenaries cost far more, 22,800 gold on floor 30

## 5.14.1 (2026-12-15)
- Sanctuary: the R key now works on sigils, the Gambler, mercenaries and altars; every sigil can be taken
- Cleaner sanctuary: bigger room, slim shop strip, one info card; mercenaries only solo, dearer, until floor yy9

## 5.14.0 (2026-12-15)
- Run Goals: every run rolls three goals that pay Soul Embers, shown in every sanctuary
- Goals get harder each time you meet them, so there is always one more set to chase

## 5.13.0 (2026-12-15)
- Nemesis: the elite that fells a hero (or brings a lone hero under 15%) gets a name, slips away and hunts you from two floors later, growing each time it strikes. Slay it for boss loot per level

## 5.12.0 (2026-12-15)
- Mercenaries: hire a Sellsword Guard, a Hired Archer or a Bound Imp in any sanctuary from floor 10. It follows you down, heals and grows stronger in every sanctuary

## 5.11.0 (2026-12-15)
- The Gambler: a golden idol in every sanctuary from floor 10 trades gold for a random piece, never Common, and often one of the sets you know
- 11 new achievements for Heat, pacts, bounties, sets, aspects, the Gambler and two affix bosses

## 5.10.0 (2026-12-15)
- Forge Sets tab: attune any Epic or better piece to a set you have found, and finish sets on purpose
- Boss affixes: from floor 30 every boss rolls Shielded, Berserk, Frozen, Arcane, Vampiric or Armored, two from floor 100

## 5.9.0 (2026-12-15)
- Bounties: from floor 5, about one floor in three posts a contract: slay the WANTED elite, hunt elites, reach the stairs in time, go without potions or open every chest. Done pays every hero a Bounty Cache

## 5.8.0 (2026-12-15)
- Curse Sigils: every sanctuary from floor 10 offers three curses. Take one for the rest of the run and gain Heat: each Heat gives +10% loot and +12% gold and XP, with no limit
- Fix: standing on an Altar of Pact no longer breaks the game

## 5.7.0 (2026-12-15)
- Set items: from floor 15, green beams mark set pieces. 9 sets; wear 2 pieces for stats, 4 for a legendary power, 6 for +25% damage and 10% less damage taken
- Auto equip never breaks a set bonus you wear, and the Pact of Glass often pays a piece of your set

## 5.6.0 (2026-12-15)
- Altars of Pact: red altars from floor 8 offer a pact for the whole floor (Blood, Flesh, Swarm, Glass, Greed), harder monsters for bigger loot
- Elite affixes really work now: Shielded, Berserk, Frozen, Arcane orbs, Teleporter, Molten, Splitter, and deep elites with two affixes from floor 60

## 5.5.0 (2026-12-15)
- Aspects: 24 legendary powers that may come on Legendary or better pieces, like lightning on hits, foes that burst when they die, damage that stacks with kills or a barrier after a quiet moment. The piece shows it in its name
- Forge, third tab (G): extract the aspect of a piece into your book (the piece is lost) and imprint any aspect of the book on another Legendary or better piece
- Pylons: about one floor in three hides a glowing pylon. Touching it gives the whole party Power, Fortune, Aegis, Conduit lightning or free spells for 30 s
- Inventory card fits long items: stats in two columns, sockets in one line, Lock and Sell side by side

## 5.4.1 (2026-12-13)
- New download for 32 bit Windows 10 (old PCs), with in-game updates like every other copy

## 5.4.0 (2026-12-13)
- The first 50 floors are small and packed with monsters, so a new hero reaches the stairs fast. From floor 51 to 99 they grow a little every floor until the big maps of floor 100
- Floors 1 to 20 are calm: many monsters, but soft ones (less attack and life), no elites before floor 8
- Less loot at the start: gear, gold and XP of the first floors come slower and reach normal by floor 40
- The bag starts with 10 slots. The sanctuary shop sells 5 more at a time (key 6) up to 50, and it is expensive. Ascend moved to key 7. Bags of 20 or more get pages ([ ] or Page Up / Down)
- Auto equip switch in the inventory (Q): Auto wears better drops at once, Manual keeps every drop in the bag. Locked pieces are never replaced
- Gear of another class can never be worn, only sold
- Summoner minions no longer fade with time. They only have life, monsters and shots hurt them, they mend in the sanctuaries, and raising them costs much more mana
- New elite affix Relentless, and Orc Brutes: they take the hit but never get knocked back
- Fix: melee blows, Whirlwind, Shadowstep and Shield Bash no longer hit enemies behind a wall
- Tank taunts, healer scaling, lords that never let go, big performance gains on crowded floors, The Watching Mass

## 5.3.0 (2026-12-12)
- The Void: a new biome even crueler than Hell. 1% of the stretches from floor 81 on (81 to 89, 91 to 99, and so on), in every mode but the Trial and the Daily. Pitch black, three times as crowded, the dark pulses and hurts away from the light, potions are weak and nothing heals at rest
- Six lords of the Void. Two lords on x5 and x9 (three with 3 heroes, four with 5 or more), x9 the cruelest with Nhal'Zeth the Unmaker. Huge starlit arenas, area attacks with many hits, each lord summons its own servants
- Fourteen bizarre things of the Void, each with its own trick
- New rarity Void: never drops by luck, only from the lords. Servants drop their lord's Essence: 5 Essences turn an Ancient piece into a Void piece at the forge (V)
- Catalog: Void column, rarity guide row and a new page 3 The Void
- Debug mode for testing (MICRORPG_DEBUG=1 or --debug, F6 F7 F8), off by default

## 5.2.0 (2026-12-12)
- Gems and sockets. Ten gems in five qualities, each one more common in its own biome. Pieces come with sockets: open more, fuse three gems into a better one, take them out again (G in the inventory)
- Loot falls on the ground and every hero sees only their own drops. A pet fetches your loot over walls, and gems and Legendary pieces left behind reach you when the floor ends
- Rare floor events: Gold Rain, Blood Moon, Horde and the Ghost Merchant
- Party pings on the map (G or middle mouse) with arrows when they are off screen
- 33 achievements that pay Soul Embers, like the Archdemon alone or a Hell with no potions
- Characters for multiplayer: your player name is asked once, then up to six characters to pick, make and name, with Always use this one. Singleplayer stays as it was
- Daily Challenge: the same 30 floors for every player each UTC day, cruel on purpose (foes 2.6x life and 2.4x attack, a mutator on every floor, weaker potions). Needs 25 Embers in Eternal Talents, only the first try of the day is ranked, clearing it pays 2 Embers
- Ranking with This PC, Online deepest and Today's Daily. Only scores go online, the game itself stays on LAN

## 5.1.0 (2026-12-11)
- Every key can be changed in Options, Controls. Movement, attack, class skill, dash, potion, ultimate, the five spells, door, inventory, abilities, map, catalog, stats, help and the party shouts
- Picking a key that another action uses swaps the two, Default keys brings the original layout back, and the choice is kept for the next runs
- The action bar, the help screen and the tips show the keys you chose

## 5.0.0 (2026-12-11)
- New interface. Life and mana (or fury) globes, a bigger action bar with every ability icon, round cooldowns with seconds, ranks on each slot, a buff bar and rich tooltips. Click a slot to cast it
- New inventory. The hero with its eight worn pieces, a 20 slot bag with icons, and a detail card that shows how each stat changes if you wear the piece. Double click or right click to wear, take off worn pieces
- Forge in the inventory. Upgrade any piece up to +10 for gold (+5 and +10 add a bonus stat), Reforge its bonus stats, Lock it so it is never sold or swapped
- Ability ranks. Every level gives an ability point, also the levels heroes already have. T opens Abilities: raise the class skill, spells and ultimate up to rank 10 for more power, area, time and less wait. Ranks 5 and 10 add more minions and totems
- Support classes work in wide areas. Sanctuary and Consecrate are bigger circles that walk with their caster. Cleric, Shaman and Paladin have an aura for friends near them. Many heals and shields now reach the whole party nearby, with new buffs Haste, Ward, Renew and Spirits
- Fury no longer drains when you stop fighting
- Summons follow their hero to the next floor and rest in sanctuaries. Raising skeletons no longer removes other minions
- New main menu with the eight heroes, new panels, buttons and the Cinzel title font

## 4.11.0 (2026-12-11)
- Multiplayer saves. Host a game has 3 saves of its own: a saved one opens at once with its floor, the host's hero and the hero of every friend who played in it. It saves on every new floor, every 2 minutes, from Save in the menu and when the host leaves
- A friend who joins again sees the heroes this host saved for them (class, level, best floor, gold) and can Continue one or make a New hero from zero, the old ones stay saved. Friends are known by a player id of their PC, or by the hero name from another PC
- A guest that loses the link takes its own hero back without asking, and a player who reopens the game before the host noticed the drop gets the same hero, never a copy
- The window fills any screen shape. 16:9 and 21:9 show more of the dungeon to the sides instead of black bars in fullscreen
- Closing the window with X saves first, like Quit

## 4.10.2 (2026-12-11)
- Multiplayer survives network hiccups. A VPN like ZeroTier or Radmin going quiet for up to 15 s no longer ends the game (before, about 5 s was enough for The host left the game)
- A guest that loses the host reconnects by itself for a minute and gets the same hero back, with level, gold and bag. Joining again later with the same name and class also gives the hero back
- WAITING FOR THE HOST and RECONNECTING notices replace the sudden kick, and the host sees which guest is lagging
- When the host really closes the game, guests see The host closed the game at once
- State packets are about 15% smaller (gear and bag only go when they change), and a guest whose input stops stands still on the host instead of running into walls

## 4.10.1 (2026-12-11)
- Multiplayer lets you name your hero (up to 14 letters, accents too). The name shows over the hero for the whole party and is kept for the next runs
- Join by IP has a Paste button and Ctrl+V, takes IP or IP:port and cleans pasted links
- Multiplayer shows your own addresses (LAN, Radmin VPN, ZeroTier) with a Copy button for friends, and says clearly that it works on a local network only and needs UDP port 7777 open on the host

## 4.10.0 (2026-12-11)
- New main menu with Singleplayer, Multiplayer (Host or Join by IP), Eternal Talents, Options and Quit. The pause and death screens can quit too, saving first
- Three modes. Trial ends on floor 50 with a victory screen (rarely Hell opens on 51 to 59 and the run ends on 60), Hard ends on floor 100 with half of the deep turned into Hell, Endless never ends
- Soul Embers. 1 for a cleared Trial, 3 for a cleared Hard run, and a 1% chance from the boss of every floor ending in 9
- Eternal Talents. A permanent tree of 90 nodes in six branches with tier gates, keystone choices, bridges and a crown at the top, about 1500 embers to master, free reset. In co-op every hero brings their own tree

## 4.9.4 (2026-12-11)
- Trials grow with the floor. 5 waves on floors 30 to 50, 20 on floor 100, 30 on floor 200 and up to 50 in the deep
- In long trials every wave is stronger than the last, and a champion leads every fifth wave. Beat it to heal a little
- Longer trials pay more gold and more prizes, and the Reaper waits for them to end

## 4.9.3 (2026-12-11)
- Bosses are real bosses now. They have ten times the life of a plain enemy of their floor and hit twice as hard, with a softer start on the first floors
- The bosses of Hell have fourteen times the life, and the Archdemon more than twenty
- No other enemy has more than half the life of the boss of its floor
- The Reaper waits longer on boss floors

## 4.9.2 (2026-12-11)
- Every floor that ends in 5 or 9 now has a boss

## 4.9.1 (2026-12-11)
- Hell is now a rare disaster. Only 3% of the stretches past floor 50 turn into Hell
- Its demons hit almost twice as hard as a normal floor and live longer. Going alone takes real skill
- Hell pays for it with three times the drops, far better gear, double gold and experience, and five of the best items from the Archdemon

## 4.9.0 (2026-12-11)
- The deep is alive. 16 new kinds of enemies, each with its own trick, keep appearing from floor 61 to floor 1501
- Four elder bosses take turns on floors 195, 295, 395 and on
- Dread, Mythic and Eternal veterans from floor 101 on, tougher and with more loot
- Slimes, goblins, archers and orcs no longer roam past floor 150

## 4.8.0 (2026-12-11)
- Mouse combat. The hero always faces and hits where the mouse points, even when walking backwards
- Ground spells, Leap and Blink land at the cursor, and a pixel crosshair turns red over an enemy
- Warrior, Rogue and Ranger now use Fury. It only fills by hitting enemies, their abilities hit far harder, and a full bar attacks faster
- Every class has a new passive, from Blood Rage to Backstab and Soul Eater
- Weapon swings are now drawn by weapon and follow the hero
- Removed the blue ring under the hero

## 4.7.0 (2026-12-11)
- Better graphics: heroes, monsters and bosses are redrawn in double resolution with outlines and light, they sway and lean as they move, and floors and walls have depth, shadows, moss and bones.
- Hell: past floor 50, any stretch of nine floors may turn into Hell, by luck. Demons, lava, much harder enemies, double loot, and the Archdemon Malgoroth at the end, who drops three of the best items.
- 16 stronger spells on keys 4 and 5 for every class, learned at levels 16 and 24. They cost much more mana, recharge slower and the strongest need time to cast.
- The Summoner raises archers, a bone golem and a fire demon. Raise Archer replaces Bone Spear.
- Speed has a limit for each class now. Rogues and Rangers can go the fastest, Warriors and Paladins only a little. Old heroes over the limit are brought back to it.
- Two doors in a row both open now, and new floors never place them together.
- Dark music and cursed sounds: new heavy themes, far screams, moaning spirits, crows and sudden horrors. The new sound pack downloads once (19 MB).

## 4.6.0 (2026-12-10)
- 24 new mana spells, 3 per class on keys 1, 2 and 3, learned at levels 3, 6 and 10: Frost Nova, Blink, Chain Lightning, Smoke Bomb, Guardian Angel, Earthquake, Rain of Arrows and more. Hover a class to see its spells.
- Enemies that saw you now walk around walls to reach you and keep hunting for a while. The first one to see you warns its friends, and hitting one from the dark makes it come looking.
- Ambience first: every biome has its own sound bed, with far drips, bones, growls, moans and the cries of monsters you cannot see yet. Music now plays only when you reach a new biome, then rests for a few minutes.
- Dark floors are really dark now. You see less, and monsters in the dark show only their glowing eyes.
- Low life makes your hero breathe in fear, a boss roars from far away, and lit braziers crackle.

## 4.5.0 (2026-12-10)
- Heroes, monsters and bosses have real animated looks now instead of letters. Every boss has its own body.
- Your hero wears what you equip: the helmet, armor, cloak, shield and weapon show on the character.
- 238 items in 34 kinds and 8 gear slots: head, armor, weapon, off hand, ring, amulet, cloak and boots.
- Every class has its own gear: Greatsword, Katana, Wand, Flail, Longbow, War Club, Scythe, Scepter, tomes, quivers, relics and more. You only find gear your class can use.
- The arrows that pointed to the last enemies are gone. Now the Hunter's Eye amulet shows them, and better ones show more.
- Blood and goo stay on the floor, fire burns on braziers, projectiles fly with real art.

## 4.4.0 (2026-12-10)
- Floors start small and every floor is a little larger than the last, with more rooms and more enemies
- The difficulty follows the floors: no more easy stretch, no more sudden jumps in enemies to kill
- Gear is rare now: enemies seldom drop it, elites and chests sometimes, bosses always
- New item catalog (C in the game, 4 in the menu): 70 items with their own names and icons, what each rarity means and the real chance of every drop
- Legendary, Mythic and Ancient gear has a power: fire, ricochet, stun, a second life and more
- A card shows every new find, and chests, potions and gold have real art

## 4.3.0 (2026-12-10)
- The camera is farther away and the rooms are bigger. The mouse wheel zooms.
- Ten dungeon biomes with their own tiles, monsters, boss and pools. The place changes after every sanctuary.
- Lit floors and dark floors. In the dark you see little, so find the braziers and light them.
- Every music track was reviewed. Each biome plays music written for that kind of place, battle music is only for bosses and the Reaper.
- The difficulty climbs little by little from the first floors on.

## 4.2.0 (2026-12-10)
- Music themes for the menu, every biome, the sanctuary and the bosses, by real composers.
- Recorded sound effects for weapons, monsters, doors, loot, skills and steps.
- Music and sound volume in the main menu and in the pause menu. The audio downloads once, after the update.

## 4.1.1 (2026-12-10) — first public release
- Install gameplay updates directly from the main menu on Linux and Windows.
- Keep a known mandatory update pending across restarts and offline checks.

## 4.1.0 (2026-12-10) — development build
- Prepared packages for Linux (AppImage, pacman, deb, rpm, portable zip) and Windows 10/11.
- The game updates itself from GitHub or GitLab. Small code updates install from the main menu in a second, no new download from the releases page.
- No run can start while an update is pending: the menu shows what changed and an Update now button.
- Multiplayer checks that host and players run the same version before anyone joins, and explains what to do when they don't.
- When the host leaves or can't be reached, players go back to the Join screen with the reason.
- New game icon.
