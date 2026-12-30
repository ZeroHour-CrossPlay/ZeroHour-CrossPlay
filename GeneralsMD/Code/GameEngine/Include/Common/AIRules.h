// GeneralsX @feature TigerWare 18/12/2026 Replays name the AI rules they were recorded with.
#pragma once

// The replay header starts with "GX=<rules>;". Replays without it follow the retail rules.
enum AIRules
{
	AI_RULES_RETAIL = 0,
	AI_RULES_TEAM_STRATEGY = 165,
	AI_RULES_WING_STRATEGY,
	AI_RULES_WING_SUPPORT,
	AI_RULES_WING_COORDINATION,
	AI_RULES_WING_TACTICS,
	AI_RULES_WING_FORMATION,
	AI_RULES_WING_ROUTES,
	AI_RULES_MASS_STRIKES,
	AI_RULES_HOME_WING,
	AI_RULES_GUN_MEMORY,
	AI_RULES_BOUND_UNITS,
	AI_RULES_SEEN_ROUTE,
	AI_RULES_SUPPLY_SITES,
	AI_RULES_SIEGE_FOCUS,
	AI_RULES_ARTILLERY_SIEGE,
	AI_RULES_AIR_FORCE_MIX,
	AI_RULES_UNIT_ABILITIES,
	AI_RULES_ALLY_ATTACKS,
	AI_RULES_HIT_AND_RUN,
	AI_RULES_FOREIGN_SITES,
	AI_RULES_HIJACK_DOZERS,
	AI_RULES_SAFE_ROUTES,
	AI_RULES_BATTLE_PLANS,
	AI_RULES_STEALTH_HUNT,
	AI_RULES_BATTLE_BUSES,
	AI_RULES_TECHNICAL_RAIDS,
	AI_RULES_SALVAGE_CRATES,
	AI_RULES_FIELD_FIXES,
	AI_RULES_RAPTOR_STRIKES,
	AI_RULES_SMART_SORTIES,
	// GeneralsX @feature Codex 20/12/2026 Experimental AI-vs-AI side-route comparison only.
	AI_RULES_TEST_RAID_FLANKS,
	// Forward staging and parallel bus crews; flanking remains explicitly opt-in.
	AI_RULES_FORWARD_STAGING,
	AI_RULES_TEST_FORWARD_FLANKS,
	// Shorter Buster release, crew assembly and conservative raid routing.
	AI_RULES_REFINED_STAGING,
	AI_RULES_TEST_SAFE_FLANKS,
	AI_RULES_BUSTER_RECOVERY,
	AI_RULES_TEST_RECOVERY_FLANKS,
	AI_RULES_BUSTER_RESERVE,
	AI_RULES_TEST_RESERVE_FLANKS,
	// The reserve did not improve populated-tunnel hit rate in the first
	// trial. Keep it and the flank route opt-in until better evidence.
	AI_RULES_FAST_RAID_CREWS,
	AI_RULES_TEST_TRAVERSABLE_FLANKS,
	// Alternative economic targets and safe reconnaissance approaches.
	AI_RULES_RAID_RECON,
	AI_RULES_TEST_RECON_FLANKS,
	// Default safe flank and post-dismount blast clearance; direct approach comparison.
	AI_RULES_RAID_WITHDRAWAL,
	AI_RULES_TEST_DIRECT_RECON,
	// Coordinated dismount and reserved evacuation (next preview).
	AI_RULES_RAID_HANDOFF,
	// Smaller hijack crew and clearing stalled boarding positions.
	AI_RULES_RAID_MUSTER,
	// Preserve the verified demolition/rocket behavior; keep hijack aborts under raid control.
	AI_RULES_HIJACK_RETREAT,
	// Opening payload and compact-map reconnaissance experiments.
	AI_RULES_RAID_ACCELERATION,
	// Compare a stealth infantry opening against the Technical-based opening.
	AI_RULES_WALK_HIJACK,
	// Prevent isolated, empty light transports from driving into known defenses.
	AI_RULES_FIELD_RAID_SAFETY,
	// Prioritize the first foot Hijacker and track its own actual movement.
	AI_RULES_WALK_HIJACK_PRIORITY,
	// Transport-only comparison with the same field vehicle safety.
	AI_RULES_TEST_TRANSPORT_SAFETY,
	// Prefer walking for closer starts, retain a full supported raid on
	// longer routes, and preserve exact compact raid / defense retreat orders.
	AI_RULES_RAID_PROFILE,
	// Keep the successful walking and full-crew policies; reject
	// acceleration experiments that reduced actual objective completion.
	AI_RULES_VALIDATED_RAID_PROFILE,
	// Reserve Hijackers for worthwhile mobile vehicles; compare expansion ambushes and local recovery.
	AI_RULES_HIJACK_TARGET_VALUE,
	AI_RULES_HIJACK_EXPANSION,
	// Staged dismount and post-delivery economic harassment.
	AI_RULES_SPLIT_DEMO_RAID,
	// Restrict ambushes to the intended base; wait for actual blast clearance.
	AI_RULES_RAID_CLEARANCE,
	// Suppress independently acquired targets during a coordinated dismount.
	AI_RULES_DEMO_HOLD_FIRE,
	// Recover stalled foot scouts outside their own base and bound ambush deadlines.
	AI_RULES_HIJACK_REPOSITION,
	// GeneralsX @feature ClaudeCode 21/12/2026 From Janis's Defcon 6 game: capture enemy-held tech instead of
	// shooting it, replace a lost builder before other spending, take uncontested supplies when dry, and
	// keep hackers spread out behind the base.
	AI_RULES_CAPTURE_BUILDER_HACKERS,
	// Keep continuing Technicals out of the active blast area of either delivery.
	AI_RULES_DEMO_BLAST_ROUTE,
	// Only protect the current group after its transport has cleared.
	AI_RULES_DEMO_BLAST_ROUTE_RELEASE,
	// Briefly search from a visible Dozer's last observed position and movement.
	AI_RULES_HIJACK_TRACK,
	// Shorten waits after actually reaching a vacant expansion.
	AI_RULES_HIJACK_SCOUT_WAIT,
	// Continue along the last observed builder heading, with bounded search.
	AI_RULES_HIJACK_DIRECTIONAL_SEARCH,
	// Adjust approach tiles and validate an alternate route into contact.
	AI_RULES_HIJACK_ALT_APPROACH,
	// Use the actual detector range, safe intermediate terrain waypoints and bounded capture risk.
	AI_RULES_HIJACK_DETECTOR_ROUTE,
	// Prioritize recently progressing construction and scout fresh ground.
	AI_RULES_HIJACK_FRESH_RECON,
	// GeneralsX @feature ClaudeCode 22/12/2026 From Janis's Defcon 6 game: a rich AI adds builders and production
	// buildings instead of banking its bonus money behind one busy builder.
	AI_RULES_RICH_PRODUCTION,
	// GeneralsX @feature ClaudeCode 22/12/2026 Codex's Hijacker cohort: a stolen Dozer stood where it was taken and
	// 7 of 16 died again. It now drives home at once, round the known guns.
	AI_RULES_HIJACK_KEEP_DOZER,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis: spare power before it runs short, a third builder when builders and
	// factories are all busy and money is left, and renewable income in place before the supplies run out.
	AI_RULES_STEADY_ECONOMY,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis: a stolen Dozer lays out a power plant at home at once (and with plenty
	// of money a Command Center), for our workers to finish whether it gets home or not.
	AI_RULES_STOLEN_DOZER_SITES,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis: keep an army while saving for income, save only with a free builder,
	// also for power plants, and use Control Rods and Overcharge. A sold Command Center comes back once a general's
	// power that is fired from it has been bought.
	AI_RULES_INCOME_WITH_ARMY,
	// GeneralsX @feature ClaudeCode 22/12/2026 Codex: walking Hijackers died near USA bases to Sentry Drones they cannot
	// see. A Hijacker that finds itself revealed near an enemy base backs off to where it was last hidden and keeps
	// clear of that spot for a while.
	AI_RULES_HIJACK_REVEALED_RETREAT,
	// GeneralsX @feature ClaudeCode 22/12/2026 Long games without cheats: EA's "Sell off" skirmish script sold the whole
	// base of an AI that dipped below $2000 before its first supply building, which the refused "cover bug" money had
	// always prevented. An AI without cheats keeps its base while it can still build.
	AI_RULES_NO_CHEATS_KEEP_BASE,
	// GeneralsX @feature ClaudeCode 22/12/2026 Codex: Technical raids into GLA bases on Tournament Island never got their
	// crew out. A car shot at by an unseen Stinger Site escaped, then set out again past the same site at a fifth of its
	// health. A raid now keeps clear of where a car was hit, and a badly damaged car lets its crew out at home.
	AI_RULES_RAID_HIT_MEMORY,
	// GeneralsX @feature ClaudeCode 22/12/2026 Long games: a Rush GLA lost its Barracks and Arms Dealer, its build list
	// had no rebuilds left, and it banked $126k with 18 workers for 22 minutes. With money and a builder, a lost
	// Barracks or War Factory is laid out again.
	AI_RULES_REBUILD_PRODUCTION,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game: both pocket Air Forces (Raptor wing, no ground
	// production) filled six airfields and then banked $95k and $111k while Quad Cannons kept the Raptors away. With
	// $20k to spare the pocket also builds a War Factory and trains ground units, and from $40k a second superweapon.
	AI_RULES_AIR_WING_SURPLUS,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Defcon game: Red Guards walking to an Oil Refinery held their
	// capture order for up to two minutes, ignoring their team's attack orders, and died to Janis's units without
	// shooting back. A soldier shot at by an enemy in the last two seconds now follows its team again while it is
	// still walking to the building, or once it is below half health.
	AI_RULES_CAPTURE_YIELDS_UNDER_FIRE,
	// GeneralsX @feature ClaudeCode 22/12/2026 Sentry Drones were about a fifth of all USA vehicle losses in long Defcon
	// games: cheap and listed as an infantry counter, but weak. Their real use is seeing stealth units, which is what
	// stopped walking Hijackers. USA keeps at most two, and only while a GLA player is an enemy; a team slot that asks
	// for another trains a Humvee instead.
	AI_RULES_SENTRY_DRONE_DETECTORS,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game: China sent a Red Guard 1800 away to the derrick
	// beside Janis's base while nearer ones were free, then three more after it. The nearest-tech search for the base's
	// capturer now skips buildings closer to an enemy start than to ours.
	AI_RULES_CAPTURE_OWN_SIDE,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game, Air Force wings:
	// - A Sneak Attack tunnel opened in the enemy Air Force's base with Quad Cannons beside the exit; it only evacuated
	//   for 207 s and then lost ~25 Raptors anyway. With at least six armed jets, and two for every gun near the exit,
	//   the whole wing now strikes the guns and the exit at once.
	// - Volleys were two or three pairs on mobile guns only. Stationary Gattling Cannons and Stinger Sites are volley
	//   targets now (two pairs each), and a gun beside another one is safe to strike when that one is struck too.
	// - A jet parked below 70% health waits for the airfield's repair before its next sortie.
	AI_RULES_MASSED_WING,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game: China's Nuke Silo and GLA's Scud Storm stood
	// at the build list's spot toward the front and were destroyed. A superweapon's spot moves behind the base, away
	// from the enemy starts, when a legal spot exists 120–360 behind the base center.
	AI_RULES_SHELTERED_SUPERWEAPONS,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game: nobody took the money crates in the middle,
	// nor the supply crates that missed a USA drop zone, while China and GLA were short of money. An idle ground unit
	// within 1500 fetches a crate (one each) when no enemy ground strength is known within 450 of it.
	AI_RULES_FETCH_CRATES,
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis's Hostile Dawn game: a teammate put a beacon on an enemy tech gun he
	// wanted gone, and the Air Force ally ignored it. An ally's beacon marks the nearest known enemy building or vehicle
	// within 160 as the Raptor wing's next target (four jets for a building, two for a vehicle).
	AI_RULES_ALLY_BEACONS,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis's Defcon game:
	// - The Air Force put its Strategy Center at the front of its base: it gets a spot behind the base like a superweapon.
	// - Humvees full of rocket soldiers died with them inside: a vehicle below 30% health unloads its passengers.
	// - It lost 54 Microwave Tanks and 20 Stealth Fighters from stock teams: two Microwave Tanks and four Stealth Fighters
	//   at most (the Raptor wing's own Stealth Fighters stay within that).
	AI_RULES_DEFCON_NOTES,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: China lost Gattlings to a building full of his rocket soldiers and
	// nobody cleared it. Units whose weapons kill a garrison (building clearers, vehicle flame, Microwave) go for a
	// garrison near our army, two per building; a vehicle that can't clear it and is hit from inside backs off; with
	// none at hand and $2k+ the AI trains the cheapest one it can.
	AI_RULES_GARRISON_HANDLING,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the Rush AI should settle into a solid game later. From minute 8
	// (minute 4 once the rush has stalled) it builds its Command Center again with $1.5k to spare, not only for a
	// general's power; China Mavericks build an Internet Center from minute 10 with $4k.
	AI_RULES_RUSH_SETTLES,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: more units clear buildings than the first garrison rule knew.
	// A clearer is now any unit carrying a weapon that kills the people inside, read from the weapon data rather than
	// guessed from names: flash-bangs once Rangers have them, Microwave, toxin Rebels and Tractors, flame, neutron
	// shells. A clearing weapon that is not the main one is switched to first. Artillery that outranges a garrison
	// (Tomahawk, Inferno Cannon, Scud Launcher, Rocket Buggy) goes for the building too.
	AI_RULES_GARRISON_WEAPON_DATA,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: China had room behind its base and $20k but its new HQ waited
	// 11 minutes for a safe build site. A Rush AI with $3k to spare after the HQ rebuilds it from minute 6, and a
	// lost Command Center whose old site is held by the enemy is placed behind the base instead.
	AI_RULES_HQ_BEHIND_BASE,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: China's army of 26 units sat idle in its base. Healthy idle units
	// at home join the nearest fight of ours or an ally that help can still win (a raid on the base first, being
	// closest); a single unit only joins one near home. Otherwise they wait at the front of the base, behind its
	// defences on the side of the nearest enemy, ready for the next wave or defence.
	AI_RULES_ARMY_NEVER_IDLE,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: whatever is at home defends it. Every idle unit within reach of
	// the base goes for a raid there, damaged ones too, with no cap of four and no "can we still win" check; units
	// waiting at the front of the base get there fighting.
	AI_RULES_HOME_DEFENDS_ALL,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: attack timing weighed against the enemy's whole army. The AI
	// remembers the enemy units it has seen; a wave goes early when our side has 1.3x the target's defences plus the
	// owner's remembered army (and others near the target), and a wave on the clock with less than 0.6x waits,
	// twice at most.
	AI_RULES_WEIGH_WHOLE_ARMY,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: counters for the army the enemy has, in money rather than unit
	// counts and from the remembered army rather than only what is in sight now: anti-tank for tanks, anti-infantry
	// for infantry, anti-air for aircraft, both for the trained units and the teams chosen.
	AI_RULES_COUNTER_ARMY,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: later attacks need artillery against the fixed defences. From
	// minute 10 the AI keeps one long-range artillery unit for every two known enemy defences (two to six), and its
	// artillery goes with the wave instead of staying home as reserve.
	AI_RULES_LATE_ARTILLERY,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: buildings can be cleared from the air too. A Stealth Fighter with
	// Bunker Busters takes a garrison that shoots our army (one jet per building, not into more than one anti-air
	// gun), and the AI researches the Bunker Busters for it; a Chinook picks up three to five idle infantry near it
	// and combat-drops them into such a building where no anti-air guards it.
	AI_RULES_BUSTERS_AND_DROPS,
	// GeneralsX @bugfix ClaudeCode 23/12/2026 Janis: on Free Fire Zone the AI without cheats had no base all game. A
	// skirmish AI swaps its starting Command Center for the one in its build list at frame 0, and an ally's spy drone
	// stood on the spot; without cheats a blocked site was refused, so it never got one. Only buildings a dozer or
	// worker puts down are refused now; the starting base and script-built buildings go up as for everyone.
	AI_RULES_NO_CHEATS_START_BASE,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the Nuke general's tanks blow up when they die (until Isotope
	// Stability), which kills supply trucks and GLA workers next to them. Its tanks fight the dearest enemy group near
	// them (a Rush AI's from the start, a Maverick's once losing) apart from each other, and one about to die drives
	// into that group. A Rush AI playing Nuke rushes with Battlemasters only: no barracks, a second Supply Center and
	// War Factory, and waves split over two enemy supply spots.
	AI_RULES_NUCLEAR_TANK_BLAST,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: China mines single buildings, and the mines stay hidden until one
	// goes off. A mine going off under an AI's units or its allies', or under their fire, tells it which building is
	// mined, as the blast tells a player. Its infantry and light vehicles keep out of that ring and fight from outside
	// it, and other buildings of a player who mines are kept clear of too, until a unit with a splash weapon has fired
	// at the near side of the ring. China AIs buy mines for their exposed buildings.
	AI_RULES_MINE_MEMORY,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the AI kept only GLA's empty Technicals out of the known defences
	// when they had no company. Any side's light vehicle on its own now does so: a Humvee, Combat Bike, buggy or Quad
	// Cannon.
	AI_RULES_LONE_UNIT_SAFETY,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: air raids on the economy in the opening. The Infantry general's Helix
	// (eight seats, all firing from its bunker) takes Minigunners along with its Tank Hunters, for workers and rebels. A
	// Rush AI playing the Air Force general trains a second Chinook, whose riders fire out of it, and sends it with
	// Missile Defenders after supply trucks and workers, away from anti-air. Neither against China.
	AI_RULES_GUNSHIP_RUSH,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: USA's supply Chinooks land at the supply pile, which lies away from
	// the base. A China Rush AI against USA keeps two Gattling tanks behind the pile its nearest Supply Center draws
	// from and shoots the Chinooks as they land; the Nuke tank rush trains them besides its Battlemasters.
	AI_RULES_SUPPLY_AMBUSH,
	// GeneralsX @bugfix ClaudeCode 23/12/2026 Janis: the Helix or Combat Chinook opening was chosen anew every second
	// from the current enemy's known faction. Turning on an enemy not yet seen, the Rush AI stopped training the Helix
	// with its Airfield already built (3 of 6 test games). The opening now stays once chosen.
	AI_RULES_STEADY_AIR_RAID,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: a Helix cannot outfly jets. It kills them on the ground, or the
	// Airfield before it has any: parked jets first, then a jetless Airfield, then supply trucks and workers.
	AI_RULES_HELIX_GROUNDS_JETS,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: dozers and workers clear mines; players do it rarely, where the
	// mines keep killing their units. A GLA worker may come out of the tunnel nearest the mines.
	AI_RULES_MINE_CLEARING,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: a GLA Rush AI digs a tunnel hidden on the flank of the enemy base,
	// loads its army into the network at home meanwhile and attacks out of the tunnel when it opens.
	AI_RULES_HIDDEN_TUNNEL,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: GLA attack waves ride the tunnel network. Where the enemy base is
	// far, the AI digs a forward tunnel short of it; wave units near a home tunnel go in there and come out forward.
	AI_RULES_TUNNEL_WAVES,
	// GeneralsX @bugfix ClaudeCode 23/12/2026 Janis: infantry stood still on its way into a vehicle or building. Loading
	// gave each soldier an order for every vehicle in reach twice a second, and a team's garrison script ran again every
	// frame once its first member was inside. Each order restarts the path. Whoever is on the way keeps its order now.
	AI_RULES_STEADY_BOARDING,
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: players need no waypoints, so the AI should not either. A map
	// without base perimeters, a combat zone or approach paths gets them computed at game start from the start
	// positions and the ways the ground offers (AISkirmishMapData), so the skirmish scripts launch, guard and defend
	// there too.
	AI_RULES_COMPUTED_MAP_DATA,
	// GeneralsX @feature ClaudeCode 24/12/2026 A map made without AI players (the [NMC] maps among others) left the AI
	// idle: the standard skirmish scripts only attach to the map's own "Skirmish..." players. Such a map gets them added,
	// one per playable faction, when an AI takes part.
	AI_RULES_STANDARD_SKIRMISH_SIDES,
	// GeneralsX @bugfix ClaudeCode 24/12/2026 China AIs with cheats sold their whole base in the first minute: EA's
	// "Sell off" script starts a 10 s timer while the AI is under $2000 before its first supply building, and sells
	// everything when it runs out without looking again. The Supply Center came up as the timer ran out. Every AI now
	// keeps its base while it can still build, as an AI without cheats already did.
	AI_RULES_KEEP_BASE,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: the build order of the people online (3756 online games played back
	// in the replay lab). The AI put its first defence up at 1:20 and its War Factory, Fire Base and tech buildings one
	// to four minutes after them. The first defence now waits for the War Factory or Arms Dealer (or minute 3, or an
	// enemy near the base), and a building the online players had by a given minute goes before the rest of the list;
	// a minute late and still not planned anywhere it can go up, it is laid out near the base center. (On Twilight
	// Flame the Superweapon General banked $80k and built nothing from minute 4 to 11, its Airfield never reached.)
	AI_RULES_ONLINE_BUILD_ORDER,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: the army mix of the people online. Spare money went to whichever
	// vehicle came first in the unit list, never to aircraft: Toxin Trucks, Red Guards and Listening Outposts piled up,
	// Rocket Buggies, Auroras and MiGs hardly came. Units are now weighed by how far our spending on them is below the
	// share the winners online give them with that general, spare money may buy aircraft, and a team asking for a unit
	// we have 10 points too much of gets the one furthest below instead.
	AI_RULES_ONLINE_ARMY,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: aircraft that no team flies strike on their own, as online players
	// do: Auroras at buildings and artillery, MiGs and Raptors at armies, helicopters at supply trucks, workers and
	// armies, in pairs or threes. They take the way with the fewest known anti-air guns (online, Comanche and Helix
	// flights met a half to a third of the fire of the straight way), and a helicopter below 40% health flies home round them.
	AI_RULES_AIR_STRIKES,
	// GeneralsX @bugfix ClaudeCode 24/12/2026 Janis: during No Rush the AI still fired Comanche rocket pods and Missile
	// Defender lasers at a protected base and sent soldiers, tanks and its scouts in there, where they could do nothing
	// and died. AI units now refuse any order into such a base unless they get there after No Rush is over, their
	// ability buttons skip what stands in it, and who is in there anyway comes home. Drones still look around.
	AI_RULES_RESPECT_NO_RUSH,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: upgrades as the winners of online games buy them. The AI bought
	// 6-11 upgrades by minute 15, nearly every one in every game and the first at minute 2-3 (Black Napalm with no
	// Dragon or MiG); the winners bought 3-7. When winners buy, the units an upgrade improves are worth about twice its
	// price and the army six times or more. The AI now picks its own upgrades by that measure, among all its buildings
	// offer, and EA's skirmish scripts no longer order them.
	AI_RULES_UPGRADES_THAT_PAY,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: workers as the winners of online games keep them. USA and China
	// AIs kept three supply vehicles per supply building, the winners two; GLA AIs worked one Supply Stash with 11-15
	// workers, the winners put a second one down by minute 2 and a third by minute 8, with about eight workers each.
	AI_RULES_WORKERS_LIKE_WINNERS,
	// GeneralsX @feature ClaudeCode 24/12/2026 Janis: income as the winners of online games grow it. Without bonus money
	// the AI's income stayed at $4.5k a minute from minute 3 on, while the winners' grew to $7k by minute 10: from
	// minute 6.5 to 10 they buy Supply Drop Zones, Black Markets or Hackers, about one more a minute (China: about
	// three Hackers), and hold $3-4k before each. The AI bought them only with the whole price and $500 more in hand,
	// which it never had without bonus money. Now, once it owns fewer than the winners had bought by that minute, it
	// keeps the price back from its units, teams, buildings and upgrades until it can buy the next one.
	AI_RULES_INCOME_LIKE_WINNERS,
	// GeneralsX @feature ClaudeCode 25/12/2026 Janis: people who beat EA's Hard AI put 8-10% of their spending into
	// defenses by minute 15 (USA 9-13%, China 8-9%, GLA 5-6%), twice their share against people, and their first one
	// stood at minute 2 instead of 3; the AI kept attacking those defenses, which killed 2-4 times their price (0.6
	// against people). Behind them they had their tech as early as against people (86% by minute 8) and as much
	// income. Now, when every enemy is a computer, the AI keeps its defenses at that share of what it spent, puts the
	// first one up from minute 2, and holds money for its tech and income while they stand. Against people it no longer
	// keeps money back for income or for the winners' buildings: without these defenses that lost to the older rules.
	AI_RULES_DEFENSE_VS_AI,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: people who beat EA's Hard AI pick what their units shoot at: the
	// most expensive unit near the target twice as often as by chance, a long-range one 55% of the time against 38%,
	// and each kind of unit at what it is good against. Our army won its fights (1.2-1.6 times the value it lost) but
	// lost 29 buildings a game to the tanks that reached them. Every half second each fighting ground unit now shoots
	// the enemy in its reach it destroys the most value of per second: price times the share of health its weapons
	// take after armor, a quarter more for long-range units and for units shooting at our buildings.
	AI_RULES_TARGET_CHOICE,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: against EA's Hard AI our army won its fights but lost 29 buildings
	// a game before minute 20, two thirds of their value to tanks: defenses, factories and power plants 270-580 from
	// the base center. The AI only came home when enemies outweighed it at the center itself or threatened its supply
	// buildings and workers; in 30% of the losses none of its ground units stood near. Now the building tells the AI
	// who hit it, and within half a second the nearest home units, and any of ours within 1500, go for that attacker:
	// enough of them to outweigh the enemy force there by half again.
	AI_RULES_DEFEND_BUILDINGS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: a GLA player pulls Quad Cannons out of a tunnel when enemy aircraft
	// come near it, and sends them back in afterwards; not when the aircraft are shooting at that tunnel, where tunnel
	// and Quads would die together. The AI now does the same with the anti-air units waiting in its network, and from
	// this rule on, units sent against an attacker they cannot see go to where its shots come from, not to the building.
	AI_RULES_TUNNEL_ANTI_AIR,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: people who beat EA's Hard AI make each attack wave bigger than the
	// last: 1.4 times after one that went well, 1.6 times after one that went badly, and wait longer after a bad one.
	// Our waves stayed at five units the whole game, and the one after a good wave was smaller. Now the AI judges each
	// wave by what its units destroyed against what they lost; after a bad one the next goes only with 1.5 times the
	// value (at most 150 s of waiting), after a good one with 1.2 times (at most 60 s).
	AI_RULES_WAVES_FROM_RESULTS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: our AI lost 12.7 workers and supply trucks a game before minute
	// 20 against EA's Hard AI, people who beat it 5.4; half died inside the base, a third just outside it, mostly to
	// tanks. Every second, an enemy fighter in sight that comes within its reach and 250 more of one of our workers
	// (of a Chinook: one that can shoot aircraft) is met as an attack on a building would be, before it fires; a hit
	// worker calls for help too. Where we are weaker there, the worker moves away (a Chinook below 60% health only)
	// and returns once the threats are dead.
	AI_RULES_PROTECT_WORKERS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: money decides games. People who beat EA's Hard AI killed 10.4 of
	// its workers and supply trucks and 1.3 supply buildings a game before minute 20; our AI killed 2.9 and 0.2. From
	// minute 4, every 75 s at most, the two to four fastest healthy units waiting at home raid the most valuable income
	// in sight that is not guarded much and not in an enemy's main base: trucks, workers, dozers, supply buildings and
	// oil derricks, also the supply piles the enemy gathers at, and Chinooks when a raider can shoot aircraft. They
	// take the next one nearby after each kill; outmatched on the way they come home, but at a truck, worker or
	// Chinook they stay until it is dead. Otherwise they come home when nothing is left or after two minutes.
	AI_RULES_INCOME_RAIDS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: players put infantry into buildings, rocket soldiers above all,
	// where tanks come: inside they take little damage and their rockets outrange most guns. The AI left its own
	// bunkers to EA's scripts and the civilian buildings empty. Every two seconds idle infantry fills our free bunkers
	// and fire bases, and civilian buildings on the ways into the base as a player mans a map's fronts: 4 a front at
	// first, 6 from minute 10, 4 more where enemies came by lately; 3 beside an outlying supply building. Rocket
	// soldiers go first and are trained for seats nobody fills; past that share they stay in the army. They stay in,
	// even in a building about to fall, and only leave before an enemy that clears buildings (flame, toxins,
	// flash-bangs, Microwave, artillery) gets in reach.
	AI_RULES_GARRISON_INFANTRY,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: money decides most games, and people who beat the Hard AI claim
	// supplies early: their second supply center goes down at minute 1.9, a third by 3.5 and a fourth by 6, where ours
	// built the second only once the first pile ran dry (minute 6). The AI now keeps that schedule on every side,
	// replaces drained centers, and leaves a due center's price in the bank for up to a minute.
	AI_RULES_CLAIM_SUPPLIES,
	// GeneralsX @feature ClaudeCode 27/12/2026 Janis: players put two rocket soldiers in a Humvee and later a sniper
	// in some of them; the winners loaded transports 12-15 times by minute 10. A small transport the passengers
	// fire from takes two rocket soldiers while it waits at home, trained when none stands idle, and every second
	// one a sniper once one can be trained.
	AI_RULES_HUMVEE_CREWS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis's review of a Tournament Desert game against Hard: the AI sent its
	// builder to a small pile in the middle, where it stood for a minute waiting for the money and died; it built two
	// War Factories on one supply center; its big pile on its own side came at minute 5.5. People on that map put their
	// second supply center on their own side pile at minute 1.1 and their second War Factory at minute 3 to 5. A
	// Maverick AI (not the Rush AI) now takes a pile on its own half before a nearer one toward the enemy, claims a
	// near one from minute 1, builds no more War Factories than it has working supply centers in the first six minutes,
	// and keeps a builder at home while it cannot pay for an expansion or the spot is not safe.
	AI_RULES_OPENING_SUPPLIES,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: a supply center goes where its trucks barely drive. EA put it at
	// the closest legal spot, so trucks did not fit between pile and center and drove round it. It now stands at the
	// gap that made the most money per worker in our measurements, on the side facing the base where that is free.
	AI_RULES_SUPPLY_SPOT,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: the bunker rule took the Red Guard walking to capture the oil
	// derrick. A captured building is worth more than the soldier, so no unit busy capturing goes into a building.
	// Snipers are as welcome in buildings as rocket soldiers, one a building.
	AI_RULES_CAPTURERS_STAY_OUT,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: the first Tank Hunter walked alone into the enemy's Stinger
	// site. It was the scout, sent to look at an enemy start the AI already knew. A ground scout now turns back as
	// soon as it sees an enemy defense: into an empty civilian building nearby, one it can shoot the defense from
	// first, else home. Later trips go only to that building.
	AI_RULES_SAFE_SCOUTS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: a soldier capturing a building keeps at it even under fire and
	// hurt: the building is worth more than the soldier. Only while still walking to it does it answer the fire (from
	// AI_RULES_CAPTURE_YIELDS_UNDER_FIRE). Black Lotus has her own capture and is not held to it.
	AI_RULES_FINISH_CAPTURES,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: 95% of what our army killed by minute 12 were army units; the
	// winning players' kills were 19% buildings and 11% workers. Workers, trucks and dozers count three times their
	// price in the target choice, and a unit nothing armed can reach shoots at Supply Centers and oil derricks in reach.
	AI_RULES_ECONOMY_TARGETS,
	// GeneralsX @feature ClaudeCode 26/12/2026 Janis: people who beat EA's AI placed their first defense at minute 1.7,
	// 820-930 from their base where the ground narrows; ours came at 2.9, at the base edge. Against computers the
	// first now goes up from 1.6 min. After the first, defenses close the narrowest place on the way in that cannot be
	// walked around, as many as its width needs, no farther than 950 from the base. A site there that is not started
	// within 45 s is given up; one that enemies stand at is given up and built nearer home at once, on the same way in (27/12/2026:
	// half of them were never built, the enemy walks through there, and each one held back the next defense and the
	// units' money). Both only in team games and against computers with bonus money: in a fair 1v1 they lost
	// head-to-head 17:22.
	AI_RULES_FORWARD_DEFENSES,
	// GeneralsX @feature ClaudeCode 27/12/2026 Janis: a GLA Supply Stash 30 from its pile stood where income starts to
	// fall. Measured with six workers: about 2,700 a minute from 0 to 30, 2,491 at 50, 2,238 at 80, 1,943 at 120. A
	// stash now goes 15 from the pile, inside the flat range; trucks and stashes of the other sides are unchanged.
	AI_RULES_GLA_STASH_CLOSER,
	// GeneralsX @feature ClaudeCode 27/12/2026 Janis: winners with the Air Force general spent under 2% on Stealth
	// Fighters, ours 4-13%; King Raptors were 21% of their first six minutes in a 1v1 against USA, 14-15% against China
	// and GLA, 7% over the game. Winners with the Infantry general spent 15% of their opening on Minigunners and 7% over
	// the game, ours 32-49%: their Minigunners came in Troop Crawlers, their Tank Hunters in Listening Outposts. Stealth
	// Fighters wait for minute 10 and stop at two, King Raptors stop at two in a 1v1 against China or GLA, and
	// Minigunners at two and one for every two Tank Hunters; a Listening Outpost or a Comanche is trained instead.
	AI_RULES_AIR_INFANTRY_MIX,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: in team games, Air Force players whose nearest enemy was 1.3x and
	// more farther away than their allies' spent 15% of their army on King Raptors (19% in the first ten minutes),
	// exposed ones 9% (Hostile Dawn: 21% against 4%). The Raptor wing now flies from such a shielded start from minute 5,
	// in 2v2 too; an exposed Air Force general keeps a normal army to defend itself, in 3v3 as well.
	AI_RULES_SHIELDED_RAPTORS,
	// GeneralsX @bugfix TigerWare 28/12/2026 No Rush also stops Hijackers, Saboteurs and car bombs in a protected base.
	AI_RULES_NO_RUSH_HIJACK,
	// GeneralsX @bugfix TigerWare 28/12/2026 Silent River, Toxin against Infantry: every second a Rebel on its way to an
	// oil derrick was sent against an occupied bunker, and then back to the derrick. 93 captures were broken off, none
	// of a derrick succeeded. Units on their way to capture something no longer clear garrisons.
	AI_RULES_CAPTURERS_SKIP_GARRISONS,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: top players with the Infantry general got into a civilian building
	// in 56% of their 1v1 games, at 0.24 of the way to the enemy, and out again after 2.2 minutes (winners 2.5). The
	// skirmish scripts' garrison teams walked to the nearest one anywhere: a median 785 (90%: 1,580), 42% died before
	// they were in, and those inside stayed 5.5 minutes, most for good. A script team now takes a civilian building only
	// within 600 of it, on our half of the way, with no enemy at it, and comes out to the army after two minutes inside
	// once no enemy is within 500.
	AI_RULES_GARRISON_HOPS,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: when its opening waves left, the Rush AI's ground army was 1-2%
	// free: a fifth to almost a third gathered in script teams and a sixth to a fifth stood guard at home, so it sent
	// $1,300-1,800 while $2,700-5,000 stayed home and nothing stood in the enemy's third at minutes 2-5. Top players
	// attack together, with about 1.6 times what they meet. In its first five minutes a Rush wave also takes the units
	// of teams still forming (waiting or walking to their gathering point; capture teams keep their job) and those
	// guarding at home, out of their script teams, its scouts, which stop scouting while the
	// rush lasts (Janis), and the guards of outlying supplies, and keeps nobody back; hurt units still repair first (Janis).
	AI_RULES_RUSH_WHOLE_ARMY,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: top players who attacked before minute 4 had their second supply
	// building at minute 1.0 in 71% of their 1v1 games, about 770 from the first and a little behind their base; the Rush
	// AI had it at minute 3.0 (17% by minute 1.5), and China's often stood on the same pile as the first. The opening
	// supplies of AI_RULES_OPENING_SUPPLIES now apply to the Rush AI too: a near pile on our own half from second 30,
	// and the Nuke tank rush's second center goes there instead of beside the first. The starting money pays for it: the
	// Rush AI keeps its price only from when it is planned until it is put down, and goes on training units (Janis).
	// Also holding the War Factory's price, with units waiting for the factory, left the new gatherers unguarded and
	// lost them to Maverick. With USA and China the first Barracks comes after the first War Factory and the planned
	// supply buildings, as with top players; trained from it before, infantry spent the factory's price while both
	// dozers built supply buildings, and the USA factory came at minute 3. A pile up to 1200 from the base counts as
	// near for the Rush AI (1000 before).
	AI_RULES_RUSH_SECOND_SUPPLY,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: by minute 2 of their 1v1 games, top players with USA and China had
	// bought one dozer and four gatherers with two supply buildings, and with GLA 13-14 workers. Maverick and the Rush AI
	// bought two or three dozers (the skirmish scripts' "Replace Dozer" team, a dozer every 10 seconds from second 11),
	// four or five gatherers and about 20 GLA workers: about $2,000 more, the price of a War Factory. In their first three
	// minutes they now keep to two dozers (the first and one more) and two gatherers per supply building, and GLA to 15
	// workers, in their own purchases and in the script teams they build, while they have less than $20,000. With two
	// builders, nothing but power, supply buildings, the first Barracks and an Airfield goes before the first War Factory.
	AI_RULES_WORKER_CAP,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: 22% of Maverick's units against Hard died right after a move that
	// their alert or aggressive mood had turned into an attack-move, 1,814 of 3,971 on their way home to be repaired: they
	// stopped for each enemy they passed. The garrison teams' infantry died the same way. Moves that pull units back (repair
	// trips and other ways home, stepping out of a defense's reach, a hurt unit stepping back, a lone unit joining the
	// others) now stay plain moves until the unit's next order. Not for the Rush AI: with them it did clearly worse against
	// the Hard AI (7 setups better, 16 worse).
	AI_RULES_PLAIN_RETREATS,
	// GeneralsX @bugfix ClaudeCode 28/12/2026 Janis: with two supply buildings planned, the base builder gave the turn to
	// the first in the build list. A builder walked to the other; once there, the first had the turn and waited, as only
	// one far pile is walked to at a time, and after 90 seconds the builder walked off to the first. A Rush AI's second
	// supply building, and everything after it, waited four minutes with $5,000 in the bank. The supply building a
	// builder is walking to now goes before the other planned supply buildings.
	AI_RULES_SUPPLY_WALK_FIRST,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: Maverick's USA and China opening was power, Barracks, supply
	// building, supply building, War Factory (the opening of 16/12/2026 waited for the Barracks); top players build
	// power, both supply buildings, the War Factory, then the Barracks. Our second supply building came at minute 1.4
	// (theirs 0.8-1.0) and the USA War Factory at 2.5 (theirs 1.3). The second no longer waits for a Barracks. GLA's
	// top players start with the Barracks; theirs is not changed. Janis: while the first builder puts up the Power Plant
	// the second drives to the second pile, so it builds there as soon as the power is up; no builder should stand idle
	// in the opening. (Tested and dropped: the Barracks waiting for both supply buildings and the War Factory, which
	// cost about $2,500 of infantry in the first six minutes.)
	AI_RULES_SECOND_SUPPLY_FIRST,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: a unit is paid for when it is queued. The scripts' priority teams
	// and batches queued behind a unit in training: in the first three minutes $350 on average waited paid for in the
	// queues, a GLA Barracks held two units on average and up to six. A Maverick AI's factory now takes a unit only
	// while it trains nothing; a finished unit makes the AI queue the next at once.
	AI_RULES_ONE_UNIT_QUEUED,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: of 35 Dozers our AIs stole in 360 test games, 21 never laid out a
	// building: the sites went down only once the Dozer stood idle outside our base, with $300 to spare beyond the Power
	// Plant and $6,000 beyond the Command Center, and 20 of the 35 were destroyed again, most within seconds. A stolen
	// Dozer now lays out its army's Power Plant the moment it is ours, wherever it is, as soon as its price is in the
	// bank, and the Command Center too when that price is there; our own workers finish them while it drives home.
	// While our Hijacker is a few seconds from a Dozer it goes for, the price of that army's Power Plant is kept.
	AI_RULES_DOZER_SITES_AT_ONCE,
	// GeneralsX @feature ClaudeCode 28/12/2026 Janis: top players took another army's Dozer in 6% of their 1v1 games,
	// first at minute 6.7. Our GLA trained the Hijacker meant for Dozers in 39 of 144 games against USA or China (team
	// games only once a Dozer had been seen), at minute 5.4, and it went for a Dozer 5 times. GLA now trains it at
	// minute 1 against any USA or China enemy, and until minute 10 it waits beside the pile where the nearest of them
	// puts its next supply building, the place a Dozer comes to and stays at, and hunts Dozers seen within 2400. Two at
	// most, until minute 5 (Janis: by minute 10 the enemy has defenses): training one after each loss, 41 in 60 games
	// lost 23 and took no more Dozers.
	AI_RULES_EARLY_DOZER_HIJACK,
	// GeneralsX @bugfix ClaudeCode 29/12/2026 Janis: factories stood idle with money in the bank, 40% of the time from
	// minute 6. In 58% of those moments the money was held back for a planned supply building or the winners' next income
	// building, leaving under $1,000 to spend (median $650 of $2,600). The held-for building seldom came: planned supply
	// buildings waited 3.5 minutes on median with a safe site, a builder and the money there, because another priority
	// building (War Factory, Strategy Center, Airfield) took the builders' turn and was then refused for the held money.
	// A building the held money does not leave room for no longer takes the turn, and a planned supply building the
	// builders skip (no longer safe, or now nearer the enemy) no longer holds money. (Tested and dropped: the income
	// building the money is held for before all other priority buildings, 5 setups better and 11 worse against Hard.)
	AI_RULES_HELD_MONEY_BUILDS,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: factories should not stand idle; whenever one is free, it takes
	// the next unit. With money held for nothing, 1 in 4 idle moments had a unit waiting for a busy factory of another
	// kind while this one had nothing ordered, and with $50k at the start factories stood idle with $20-36k free. A
	// Barracks, War Factory or Airfield with nothing to train and no team's order waiting for it (Janis: event-driven:
	// its unit came out, it was built or captured, an order was cancelled, one of its aircraft was lost, the free money
	// grew while it waited; every 2 seconds a look over all as a safety net) trains at once the
	// unit of its menu furthest below the online players' share, or for the Rush AI the one it owns most of, while the
	// free money pays it and $500 stay. With $15k in the bank and every factory of a kind busy, another one goes up
	// (3 War Factories and 2 Barracks, 4 and 3 from $25k), with 3 builders (4 from $25k). With $12k in the bank the
	// income limits (14 Supply Drop Zones or Black Markets, 28 hackers) no longer hold: one more per $4k.
	AI_RULES_IDLE_FACTORY_UNITS,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: should the Rush AI turn into Maverick later? Top players who
	// rushed (army worth $7.8k by minute 4, 25 of 73 1v1 games of 8 minutes or more, 84% won) did not: they kept
	// 70-75% of their spending on the army and built up beside it, the third supply building at 3.9 minutes, the
	// Strategy Center, Propaganda Center or Palace at 7.8 (72%), its upgrades growing to 9% of their spending. Our
	// Rush AI had it in 0-12% of games. From minute 6.75 its price is kept back (whatever the armies: against Hard ours
	// was behind and never saved), it takes the builders' turn, and it goes down once the price is in hand, against
	// people too. USA rushers with Humvees had their Strategy Center at 8.3 too. China's rushers put their third supply
	// building down at 5.4 minutes, USA's and GLA's at 3.9: China's Rush AI now waits for minute 5 with it.
	AI_RULES_RUSH_TECH_BUILDING,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: are 28 hackers and 14 income buildings too few? The schedule we
	// followed (winners of 15-minute games) ended at 14 hackers by minute 13 and 8 Supply Drop Zones or Black Markets
	// by 13.6. Top players and winners of games of 25 minutes or more (470 China, 526 USA, 548 GLA player-games) had 14
	// hackers by minute 10.6 and 39 by 16.5, 9 Supply Drop Zones by 14.7, 15 Black Markets by 16.8 (each as far as half
	// of them went); hackers by game length: 5-8 in games of 12-18 minutes, 17-22 in 18-25, 42-49 in longer ones,
	// the Infantry General's like the others'. The AI now follows those, so its limits grow with them.
	AI_RULES_LONG_GAME_INCOME,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: when Jarmen Kell shoots a Dozer's driver, the Rebel Ambush drops
	// rebels beside it to climb in, when no soldier of ours is near. While Kell is out hunting, the scripts keep the
	// ambush for that. Kell went for a Dozer in 3 of 60 games.
	AI_RULES_DOZER_AMBUSH,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: the Stealth General's Hijackers need no promotion and walk unseen.
	// From minute 4 it keeps one for each enemy vehicle worth $700 or more we know of in the open that no known
	// detector covers, three at most, and each of them hunts; before, one at a time. In 60 games against Hard its early
	// Hijackers waited at the enemy's next supply pile and took no Dozer before minute 8: Hard's Dozers worked inside
	// its base, which counted as guarded for an unseen Hijacker. Now for the first 6 minutes, before detectors are
	// about, its two early Hijackers walk through the enemy base from one known building to the next, looking for the
	// Dozers where they work (Janis: the stolen Dozer puts down a Power Plant for a worker at home). They leave a Dozer
	// that a gun will cover by the time they get there, one still being built included, and one a detector sees with
	// armed enemies about, and look for another or wait in the base. Janis: a Patriot alone does not keep them out, it
	// hits infantry badly and only shows them to others.
	AI_RULES_STEALTH_HIJACKERS,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: in 85% of their 1v1 games, top GLA players had started a tunnel on the
	// way to the enemy by minute 3 (the first at 1.2-1.3); ours did in 5%, the first at minute 5, with a tunnel at home first
	// and only where the bases are far apart. Their worker leaves about 19 s before the Barracks is done, before it is even
	// placed, so it is at the spot or near it when it may dig. The spot is 38-55% of the way to the nearest enemy: beside an
	// oil derrick there (25% within 200, 8% by chance), else a big supply pile (10%, 5%), else on the line between the bases.
	// The worker takes no other work meanwhile. The tunnel is paid from the income that comes in as it walks; its price is
	// kept in the bank only for the last 10 s before it can dig (Janis).
	AI_RULES_EARLY_FORWARD_TUNNEL,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: with $10,000 at the start Maverick's GLA put down two Arms Dealers at
	// second 35 in a third of its games, as soon as its second Supply Stash was begun, and the worker sent ahead stood at
	// its spot without the tunnel's price. By second 100 winners had 0.8 Arms Dealers and 2.2 tunnels. The second Arms Dealer
	// now waits until the first forward tunnel is put down, until minute 2 at most.
	// Not on maps like Defcon, with several enemies and one of them close: Janis often did better there with two Arms
	// Dealers, so nothing holds the second one. A fixed plan for the Rush AI there (two Arms Dealers, massed Quad Cannons and
	// Scorpions sent in groups at the neighbour) was tried and lost more against Hard (120 games: 20 better, 28 worse).
	AI_RULES_TUNNEL_BEFORE_FACTORY,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: 37% of the tunnels top GLA players start before minute 3 stand at
	// their own Supply Stash, the most forward one first (Fallen Empire: the front pile), so units come out there the moment
	// enemies show up. The AI now digs one there once it has the money, from the Barracks on, and a second one at another
	// stash from minute 3.
	AI_RULES_SUPPLY_TUNNELS,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: derricks at a teammate's base are theirs. Our capturers went for any free
	// derrick on our side of the map: on Defcon teammates took 70 of the 124 derricks at our GLA players' bases, which
	// is $1000 at once and $1000 a minute each for a player with one supply pile. Until minute 5 they are left alone, then
	// taken if still free. Online, 32 of 33 GLA players sent someone to their own first one, half of them by minute 2.6.
	AI_RULES_TEAMMATES_OIL,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: GLA's Barracks trains a Rebel for each of the two derricks at its base,
	// then researches capturing while they walk, then trains rocket soldiers. The research came first: it kept the Barracks
	// busy for 30 s, then rocket soldiers went first, and the first Rebel came at minute 1.9, the second at 2.6
	// (online on Defcon: 1.1 and 1.6). The scripts sent Rebels to a refinery far out, and our own tunnels and the base's
	// defense called others away while they were capturing; now they stay, in every army.
	AI_RULES_REBELS_FOR_OIL,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: every army takes the derricks at its base as quickly: two Rangers, Red
	// Guards or Minigunners, then the capture research, then other infantry, and one at home leaves whatever else it does
	// for a derrick. Online on Defcon most China and USA players open with two of these, and order both captures by minute
	// 2.4 and 2.9 (median). China trained a Tank Hunter first, and the Infantry general's Minigunners were
	// ready at minute 1.5 but often sent only at minute 3 to 4: its second derrick was taken at minute 4.4.
	// A Rush AI's Nuke general, tanks only, gets a Barracks for them behind its War Factory.
	AI_RULES_OIL_EVERY_ARMY,
	// GeneralsX @feature ClaudeCode 29/12/2026 Janis: the USA and China Rush AI builds the Barracks before the War Factory
	// where online players do who attack before minute 4.5 and win: USA (75-87% on every kind of base) and the Infantry
	// general (60-100%) always, the other China armies where the oil is in the base (63 of 65 players on Defcon), except the
	// Tank general with two supplies, whose War Factory came first in 7 of 8. The Barracks trains
	// the two capturers, and others only beside the War Factory's price: they used to spend it. The second supply
	// building comes behind the War Factory where the base has one supply (on Defcon it is exposed, between two teammates).
	AI_RULES_RUSH_BARRACKS_FIRST,
	// GeneralsX @feature ClaudeCode 30/12/2026 Janis: Humvees get easier with the Strategy Center's Search and Destroy.
	// Online USA winners with Humvees had it at minute 6.1 (78% by minute 8), after 6 Humvees and the second supply center;
	// our Rush AI at 9.3 with four supply centers, though it had spent more on units by minute 6 ($24k against $18k). Its
	// price is now kept from minute 4 once 3 Humvees are out and no supply center is being saved for, else from 5.5, also
	// with enemies at the base as long as they are weaker than our units there, and the third supply center comes after it (at
	// minute 7 at the latest). Now 57% have it by minute 8 on Defcon; against Hard 22 games better, 17 worse (of 180).
	AI_RULES_RUSH_STRATEGY_CENTER,
	AI_RULES_CURRENT = AI_RULES_RUSH_STRATEGY_CENTER
};
