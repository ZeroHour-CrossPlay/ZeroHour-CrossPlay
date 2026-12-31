# Changelog

Changes in released versions, newest first. The notes of the next release are in [.github/fork-release-notes.md](.github/fork-release-notes.md).

## 1.6.27

- The Maverick and Rush AI no longer redirect their own missiles, shells and bombs in flight.
- They no longer send Spy Drones, which cannot move, to scout or attack.
- Replays name the AI version in a new way, so they cannot be mixed up with those of other releases. Your older replays still play back, but 1.6.26 and older cannot open replays from 1.6.27.
- The installation guide explains how to install the test version for iPhone and iPad.

## 1.6.26

- No Rush also stops Hijackers, Saboteurs and car bombs. Before, a Hijacker could steal vehicles in a protected base.
- AI soldiers on their way to an oil derrick no longer turn back again and again to attack occupied buildings.
- The Maverick and Rush AI learned more from the best online players:
  - With every army, they take the oil derricks at their base in the first minutes, and leave the ones at a teammate's base to them.
  - Their factories no longer stand idle while there is money in the bank, and the second supply building comes earlier.
  - With GLA, a worker walks ahead early and digs a tunnel on the way to the enemy, and another one protects their own supplies.
  - Their Hijackers hunt enemy Dozers early. A stolen Dozer builds a Power Plant right away.
  - The Rush AI opens faster, attacks with its whole army and builds a Strategy Center, Propaganda Center or Palace.
  - Humvees stay out of range of slower enemies while the soldiers inside keep firing. Ambulances drive along and heal them, so they go home for repairs less often.
- Replays recorded with 1.6.22 or 1.6.23 play back as they were played again. Since 1.6.24, their AI players did other things than in the match.
- Online: after changing the map, a start position selected before could leave you without a Command Center.
- Switching to a smaller map removes the AI players that no longer fit. Human players stay.
- Online: adding or switching AI players no longer shows the previous selection again for a moment.
- Windows: the update inside the game no longer fails at some versions while unpacking.
- The update window says when the game unpacks the update and restarts, and why an update failed.

## 1.6.25

- Online: the host kicks a player by changing their slot to open, closed or an AI. This no longer worked since September. The player sees that they were kicked.
- If your version is too old to play online, the game offers the update right there. Windows, Mac and Linux install it and restart, Android installs it in the start screen of the app, and iPhone and iPad open the download page.
- Exit works right after surrendering. Before, the defeat message closed the menu, or the game kept running for up to 30 seconds when another player had already left.
- The Maverick and Rush AI learned more from the winners of online games:
  - They defend the narrow ways into their base early, in team games and against computers with bonus money.
  - With the Air Force general, they fly more King Raptors when their allies stand between them and the enemy, and build only a few Stealth Fighters.
  - With the Infantry general, they train fewer Minigunners and more Tank Hunters.
  - With GLA, they put the Supply Stash closer to the supplies, which brings more income.

## 1.6.24

- A saved match is copied to the other players in every online lobby, with or without a password. Before, this did not work even with a password.
- Online lobbies with a password no longer limit the host's pauses to 2 minutes.
- After "Load Game", the lobby shows the computer players, teams, colors and armies of the saved match.
- The OK button for a lobby password is next to the entry field on every screen size.
- The Maverick and Rush AI learned from the winners of online games:
  - They claim supplies earlier, put supply centers at the best distance and buy the upgrades that pay off.
  - Their units shoot what they destroy the most value of, and attack waves grow after a failed attack.
  - They raid supply lines and oil derricks, and defend their own workers, trucks and buildings.
  - Their infantry mans buildings on the way into the base and rides along in Humvees.

## 1.6.23

- 44 new maps from the community come with the game, among them the contest maps of 2020 to 2023 and many for 3, 5, 6 and 7 players. They count as official maps. [Who made them](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/assets/COMMUNITY_MAPS.md)
- The map selection has a filter for the number of players.
- The skirmish menu no longer shows a second No Rush box after a match.

## 1.6.22

- Online: a new game starts with the settings of the last one you hosted: map, computer players, armies, teams, colors, positions, money and No Rush. A player who joins again gets the same army and team back.
- A drop-down menu opens again with the first click after you chose something in it.
- Android: scroll lists and menus with two fingers. In a list or drop-down menu, the entry under your finger lights up and gets selected when you let go.
- Android: an online lobby stays open for ten minutes while the phone is locked or another app is in front.
- Android: the game no longer uses more and more memory while the phone is locked during a match, until Android ended it.
- Android: the game no longer crashes when the screen turns off, or you switch to another app, while it starts.
- If the connection to the server is lost for too long in the lobby, the game says so instead of "The host has left".
- Leaving a match no longer crashes the game after the connection to the lobby was lost.
- Android: the app downloads and installs updates itself. The first time, Android asks you to allow it.

## 1.6.21

- Online matches longer than 15 minutes no longer show "The host has left" while the match goes on.
- Saves of such a match keep their players, so the match can be continued.
- Waiting in the online lobby for more than 15 minutes no longer blocks joining or starting a match.

## 1.6.20

- "Longest pause as host" shows all its choices without scrolling.
- When the game has to close because of an error, it says what went wrong and opens the folder with the details.
- Windows: a map, replay or other file with characters that Windows cannot convert no longer stops the game from starting.

## 1.6.19

- When the host pauses a match, everyone sees a countdown. After resuming, the match continues after 3 seconds.
- The host can pause for up to 5 minutes, or 2 minutes in online lobbies without a password. Choose 2, 5, or 10 minutes under "Longest pause as host" in the CrossPlay options (Gameplay).
- The online lobby lists running games in gray below the open ones, with the time since they started. Hold the mouse over a game to see its players.
- **Tooltips are back:** hold the mouse over a unit to see its name and owner, or over a supply pile to see the money left in it. On a touchscreen, hold a finger on it.
- The lobby list and match pages tell Rush AI and Maverick AI apart.
- Windows: the game no longer starts with a small window before it goes fullscreen, and it moves back when it ends up between two screens.
- Android: a long pause by the host no longer stops the match on a locked phone.

## 1.6.18

- A lost connection to the online server comes back on its own, in the lobby and during a match.
- Online matches with AI players now count for a ranking of their own: https://zerohour.tigerware.eu/ranking. "View match online" on the score screen shows the result of the match.
- Saves of matches with AI players on maps without AI paths load reliably. Saves from 1.6.17 still load.
- After a lost connection, a match that has run for 30 seconds or less is no longer saved.
- No Rush: AI players no longer send units into a protected base or fire at it with unit abilities (Comanche rocket pods, laser missiles). They set off so that they arrive when No Rush ends.
- The AI follows the build order and army mix of online players, and uses more aircraft. Its aircraft strike on their own and fly around known anti-air defences.
- The AI also plays on maps that have no AI waypoints or were made without AI players.
- AI players with bonus money no longer sell their whole base in the first minute.
- First version for Android phones and tablets, with touch controls. "Copy to phone" in the CrossPlay options shows a QR code: scan it with the phone, and the game files are copied over the local network. A match goes on for three minutes while the phone is locked or another app is in front.
- Messages in the online lobby appear once instead of twice.
- The CrossPlay options also open when the game is installed in a folder of its own.

## 1.6.17

- **The name ZeroHour CrossPlay everywhere.** The main menu button and options, the online login, the default lobby name, the Linux and macOS app and its icon no longer say GeneralsX or Generals Online. The names of the downloads, the exe and your game folders stay.
- **The update button** in the main menu looks like the other buttons, its text stays inside, and one click installs the update and restarts the game. Click it during the download and it does so as soon as the download is done.
- **Shorter version names.** From 1.6.18 on, releases are only named by their number. Versions before 1.6.17 cannot read that form, so install this release first.

## 1.6.16

- **Our own online server.** Online games now run over https://zerohour.tigerware.eu, with a Discord login. Ratings start fresh there. The page also has install steps for Windows, macOS and Linux.
- **Connections behind strict routers and VPNs:** when two players cannot reach each other directly, the relay now takes over reliably and stays connected for the whole match.
- **AI infantry no longer stands around on its way into a vehicle or building.** Soldiers got the same order again and again, up to every frame, and hardly moved for up to 40 seconds.

## 1.6.15

- **New name: ZeroHour CrossPlay.** The project moves to https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay. This release looks for updates there by itself and falls back to the old address until something is published. Older versions update to this release first, then follow along. Your game folder, settings and saves stay as they are.
- **Network games:** players with different releases can no longer join each other. Since 1.6.4 the game let them in, and matches with AI players then went out of sync.
- **Online lobbies:** the chat names players who seem to have a different version, and the host sees who is missing when pressing Start.
- **"Update Required" opens the download page** instead of a page with raw data.

## 1.6.14

- **Online after a match:** both players leave the old lobby and meet again in a new one, so a second match in a row starts for both. Before, the host started alone and the guest stayed in the lobby. Tested with two matches in a row on two PCs.
- **A local preview build no longer asks for an update before going online.** It compares version numbers, so 1.6.14 is newer than 1.6.13.
- **Mines:** AIs remember the buildings whose mines went off and keep infantry and light vehicles away from them. They test suspect buildings of the same player with a few shots first. China AIs buy mines for exposed buildings. Where a minefield keeps killing their units and no enemy fights there, a dozer or worker clears it, now and then; a GLA worker may come through a tunnel near the field.
- **China Rush AI:**
  - It opens with a Helix with a bunker and Tank Hunters (the Infantry general adds a Minigunner) and hunts supply trucks and workers.
  - The Helix cannot outfly jets, so it goes for parked jets and for an Airfield that has no jets yet.
  - Against USA, two Gattling tanks wait behind the supply pile the Chinooks load at, and never retreat. The Nuke rush builds them besides its Battlemasters.
- **Nuke general:** a badly damaged Battlemaster or Overlord drives into the most valuable enemy group nearby and explodes there. The Nuke rush builds tanks only, at first.
- **Air Force Rush AI:** against USA or GLA, it opens with a Combat Chinook full of Missile Defenders that hunts workers and dozers.
- **GLA Rush AI:**
  - It may dig a tunnel hidden at the edge of the enemy base. It loads its army into the tunnel network at home while the tunnel is dug, and attacks out of it.
  - On large maps, GLA AIs dig a forward tunnel short of the enemy base, and attack waves ride through the network.
- **All AIs:**
  - Units at home defend the base together.
  - Attack waves are weighed against the whole enemy army seen, not only the target's defences.
  - Counter units follow what the AI lacks against the enemy's air, armour and infantry.
  - Artillery joins late waves.
  - Stealth Fighters with Bunker Busters and Chinook Combat Drops clear garrisons.
  - Light vehicles keep out of known defences.
- **AI without cheats:** an AI without cheats now builds its base even when an ally's unit stands on its start.
- **From Janis's Hostile Dawn and Defcon games:**
  - Garrisons are cleared by the units that can do it (flame, Microwave, toxins, flash-bangs, neutron shells), and long-range artillery shells them from out of reach.
  - Idle units at home join the nearest fight that can still be won, or wait behind their own defences.
  - A lost Command Center is rebuilt behind the base, and a Rush AI builds it again later in the match.
  - Superweapons and Strategy Centers are built behind the base.
  - An Air Force AI with a lot of money builds a War Factory and counter units. Its Raptors strike guns at a Sneak Attack exit together with the exit, and follow an ally's beacon.
  - Capturing infantry gives up when shot.
  - USA keeps at most two Sentry Drones.
  - Idle units pick up crates.
  - Technicals avoid spots where they were hit.
  - A badly damaged transport unloads its passengers.
  - A Rush AI that lost its Barracks or War Factory builds a new one.
- **Upstream:** GeneralsX changes up to 22 December 2026:
  - online lobby and chat fixes;
  - looped sound effects;
  - a 30/60 Hz setting for single-player games;
  - safer preference files;
  - and more.
- Replays from 1.6.2 and later play back unchanged (checked with eight recorded games).

## 1.6.13

- **New, experimental: AI without cheats.** The player list in skirmish, LAN and online lobbies offers "Maverick Army (no cheats)" and "Rush AI (no cheats)", chosen per AI player. Such an AI gets no bonus money from its skirmish scripts and may not build where units stand, like a human. In test games it had about a quarter of the army of a normal AI. The usual entries keep cheating as before.
- Infantry with the capture upgrade takes oil derricks and other tech buildings instead of shooting them, and captures valuable enemy buildings (Command Centers, Supply Centers, War Factories and more) where its side is clearly stronger.
- Builders: an AI that lost all its builders buys a new one first. With $8,000 or more it keeps two builders, from $20,000 three, and from $15,000 a second Barracks, so bonus money no longer sits in the bank. When all builders are busy and every factory is training, another builder comes.
- Income: the AI watches how much money is left in its supply piles and, below $10,000, invests in lasting income first (oil derricks, Black Markets, hackers, Supply Drop Zones) while it keeps training units. Every army captures oil derricks with several soldiers at once. Chinese hackers fill the Internet Center first, the others spread out behind the base.
- Power: the AI keeps a spare power plant whenever it can pay one; the USA buys Control Rods and China uses Overcharge while power is short.
- GLA Hijackers follow moving Dozers, take the real range of stealth detectors into account and scout again before they strike: in 24 test games 16 Dozers were stolen instead of 3. A stolen Dozer drives home out of gun range and right away puts down a power plant there (with plenty of money also a Command Center); the AI's own workers finish them. Demolition Technicals no longer get caught in their own blast.
- A Rush AI that sold its Command Center builds it again once it has bought a general's power that is fired from there.
- Replays from 1.6.2 and later play back unchanged (checked with five recorded games). All players need this release for matches with AI players.

## 1.6.12

- Air Force AI, tunnel strikes: the Stealth Fighter and two Raptors gather at a safe point first, then the Raptors follow the Bunker Buster about 1.3 and 2.4 seconds later, so their missiles land on the units leaving the tunnel. In 90 controlled strikes every tunnel group and all 420 ejected units were hit.
- Air Force AI: Raptors go for repairs at 30 % health instead of 87 %, so more of them are ready; partly armed jets only take targets they can finish; no more chasing planes across the map; an enemy Sneak Attack exit near the home airfields gets top priority; strikes avoid overlapping anti-air; spare Chinooks shield airfields and defences with their lasers.
- GLA opening raids: the Technical leaves at about 2:00 instead of about 5:00, takes a safe route around known defences, picks another economic target if the first is guarded, drops its crew only where the car can get away again, and drives home afterwards. The Stealth General sends a Hijacker on foot after a close enemy's dozer or supply truck, and a full car on longer distances.
- Hijackers are kept for vehicles worth stealing; demolition crews hold their fire until everyone is out, then harass the enemy economy.
- Battle Buses fill up faster (crews trained in parallel), attack moving targets, and are taken back and refilled when their driver is sniped.
- Superweapon generals plan enough power and keep a spare plant; infantry captures neutral buildings and garrisons empty ones; Lotus stops a capture when ordered away; superweapons and other powers aim at what is worth most; late Terrorists only go with a Technical to a reachable, unguarded target; Avengers are bought according to the enemy's air force; a unit left alone keeps fighting only where it is stronger, otherwise it falls back.
- Replays from 1.6.2 and later play back unchanged (checked with four recorded 1.6.11 games). All players need this release for matches with AI players.

## 1.6.11

- The Air Force AI's Raptors strike War Factories with enough jets to destroy them (three at full health). All of them leave together, so they fire at about the same moment, and with six gathered they hit two War Factories at once. While such a strike waits for its jets, the wing holds them back; only enemies at its own base come first. In four test matches on Hostile Dawn it destroyed more buildings (295 instead of 280) and twelve times took out two War Factories at once.
- Enemies at an ally's base or beside the team's units count as close for the Raptors, like enemies at their own base.
- The Air Force AI now buys Laser Guided Missiles for its Raptors. Its shopping list had the upgrade under a wrong name.
- Raptors no longer fly at a Chinook hovering over its base again and again without hitting it; only Chinooks on their way are targets.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.10

- **Rush AI can be chosen in online lobbies again.** The slot flipped back to what it was before. The online server only knows the usual AI types, so the lobby now reports a Rush slot as Maverick there and keeps it as Rush in the game. All players need this release.
- GLA AI opens some games with a Technical raid instead of its usual start, different from game to game: two Hijackers and three rocket soldiers, five rocket soldiers (against China too), or Terrorists (five for a War Factory, two for a power plant). The Technical looks at the supply piles of the enemy base, goes for supply trucks it has spotted (nearest first) and the main pile when it has seen none, and drops the raiders there. They stay in the enemy base and ride on to the next pile, and only the Technical drives home.
- GLA AI fills Battle Buses with rocket soldiers, and its vehicles pick up the crates that destroyed enemy vehicles leave behind.
- Hijackers defend their own ground first, for example against the first unit from an enemy War Factory, and walk behind their army. The Stealth General's Hijackers hunt hidden only early in the match and away from stealth detectors. Jarmen Kell goes for dozers, Overlords and Emperors first and snipes other units on the way.
- Fixes from a playtest on Twilight Flame:
  - AIs use Sneak Attack only after they have unlocked it with a promotion.
  - The USA AI no longer runs Hold the Line before Search and Destroy.
  - AI base defenses go to the real entrance, no longer to a cliff edge that has no way through.
  - Units sent somewhere they cannot reach go to the nearest reachable place instead of waiting forever.
  - The Air Force AI no longer builds defenses at the supply piles inside its base.
  - No more Technicals after minute 7.
  - At most two Avengers, plus one for every three enemy aircraft seen. Idle anti-air units go along with attack waves.
  - A vehicle that AI infantry crews joins the next attack wave instead of driving off alone.
- The Air Force AI's King Raptors ignore missile anti-air (Stinger Sites, rocket soldiers, Patriots, Missile Defenders), which their laser shoots down. They attack War Factories, power plants, Palaces, Strategy and Propaganda Centers, airfields and supply Chinooks, with as many jets as the target needs. In three test matches the Air Force players destroyed about 40% more buildings.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.9

- **A desync in network games is fixed.** Tanks and other tracked vehicles that were about to arrive could steer by a leftover number in memory, which differs between computers, so a match went out of sync now and then. This bug is in the original game and in upstream GeneralsX too. All players need this release.
- GLA AI trains a Hijacker in the barracks once it has seen an enemy dozer, and steals an unguarded dozer, then an unguarded Overlord or Emperor, then any vehicle in reach. A stolen dozer lets it build that army's base. In a 1v1 against America or China, which start with dozers, the Hijacker comes early and waits outside the enemy base; in tests the Stealth General, who needs no Palace for it, lost far fewer Command Centers. In team games the early Hijacker did not pay off, so there it still waits for a dozer to show up.
- Damaged AI units heading home, Black Lotus on her way out and Rocket Buggies stepping back go around the enemy guns they know of instead of straight past them. Black Lotus also goes around stealth detectors to reach her target.
- Every Strategy Center an AI owns, its own or a captured one, runs Search and Destroy. In tests it beat Bombardment, Hold the Line and switching plans by situation. The USA AI used to pick no plan at all.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.8

- **Online works again.** Since GeneralsX 1.5.1 came out, the game refused to go online with "A newer version of GeneralsX (1.5.1) is available". The check now compares with this fork's own releases: an upstream release no longer locks you out, and a newer fork release, which the game downloads by itself, still has to be installed first, so friends stay on the same version.
- Based on GeneralsX 1.5.1, with its fixes: a message when QuickMatch cannot start, VSync on by default, smoother frame timing on Mac and Linux. Also from upstream: chat between Mac and Windows players arrives intact, and UTF-8 names show correctly in the online menus.
- The No Rush box in the network lobby no longer covers the army list of the last player slot when it opens.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.7

- A captured enemy worker only puts building sites down and moves on: first that army's Command Center, then its power plant, then the Supply Center, War Factory and Strategy Center as soon as each one is allowed. Two sites at most at a time. The AI's own workers at home finish them, so the captured worker is busy only for a moment.
- Its power plant comes first even when the AI has power enough, because it opens that army's Supply Center. Barracks and base defenses (Patriot, Firebase) wait until money is plentiful.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.6

- Rocket Buggies fire their volley and pull back out of the enemy's reach while they reload, and strike units they outrange. In tests they destroyed about half again as many units per lost Buggy.
- GLA AI takes the Scud Launcher promotion and keeps two or three Scuds, which no longer leave through the tunnels to defend. Where its team's army holds the ground within Scud range of an enemy base, a worker walks there and digs a Tunnel Network for the Scuds to fire from and reload in, preferably behind a cliff the enemy has to drive around. The Stealth General has no Scuds and skips this.
- China AI sends Black Lotus alone to unguarded buildings, around stealth detectors: she steals money from supply buildings and captures Command Centers, Supply Stashes, airfields with aircraft, war factories and power plants. Once spotted near armed enemies she breaks off and comes home, and looks for a quieter target. She no longer joins attack waves.
- A captured enemy Command Center or Supply Stash trains a worker of that army. It builds that army's power plant first, then its higher technology: Supply Center, War Factory, Strategy Center or Propaganda Center, airfield. Barracks and base defenses follow only when money is plentiful. Captured production buildings train their best units, and a Strategy Center uses Search and Destroy. GLA without power trains everything at half speed, so the power plant alone doubles its production.
- Jarmen Kell prefers dozers and workers, and AI infantry climb into empty vehicles nearby.
- GLA AI digs a Tunnel Network in a human teammate's base after six minutes and sends help through it when that base is attacked.
- AI teammates join an attack only when the target is not much farther from them than from the attacker. On Hostile Dawn their help used to arrive after the fight.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.5

- **The game updates itself.** At start it looks for a newer release of this fork and downloads it in the background while you are in the menus (slowly during a match), checked against GitHub's checksum. It installs when you quit; the button at the bottom right shows the download and then *Update … ready - click to restart*. Windows replaces the files in the game folder and keeps your own files there (Options.ini, hotkeys), Mac swaps GeneralsXZH.app, the Linux Flatpak reinstalls its bundle. A folder the game cannot write to (Program Files, or a Mac app started from Downloads) gets a button to the release page instead. Install this release by hand once; later ones arrive by themselves.
- Air Force AI attacks with its Raptor wing only where it has seen the whole route. Elsewhere the wing covers its allies. On Hostile Dawn the pocket now loses about half as many aircraft.
- Air Force AI takes the Spy Drone with its first promotion and the Carpet Bomb with its second, and uses both. Where the enemy starts close, as on Defcon 6, its Raptor wing stops at eight Raptors, so more money goes to the ground army. Where it starts far, as on Twilight Flame, the wing grows to twenty Raptors once the money is there, and to twenty-four when the AI is rich.
- AI units use their own abilities: Comanches fire rocket pods into groups of enemies (the AI now buys the upgrade), Jarmen Kell shoots the crews out of expensive vehicles, Missile Defenders fire their laser-guided missiles and Black Lotus shuts down enemy vehicles. Rockets are not fired where they would hit your own units.
- AI teammates join your attacks. When six or more of your units fight at an enemy base, your AI allies send their free army there, at most every 45 seconds. Allied AIs already attacked together; now they also follow a human teammate.
- AI players place a new Supply Center only where no own one already serves the pile, and also use a supply in their own base that they have not seen yet. On Tournament Desert the rush AI built 12 to 17 Supply Centers before, several of them side by side; now it builds 4 to 6.
- AI attacks go for supply buildings, then the Propaganda or Strategy Center, war factories and airfields, then power plants and barracks. The Command Center comes last. Power plants rank higher when they power base defenses.
- AI artillery that outranges a base defense shells it, while shorter-ranged units wait outside its reach. The range check reads a Patriot Battery's own range, not the longer range it borrows from a neighbouring Patriot.
- Away from Hostile Dawn the Raptor wing guards the side of the base the enemies come from, and Raptors remember where hidden anti-air shot at them.
- Stinger Site soldiers stay at their site. Before, the AI sent them on raids, where they died and the site replaced them for free.
- The AI trace (`-aiTrace`) also logs captured oil derricks, money from scripts and crates, construction sites and the AI's attack targets.
- Replays from 1.6.2 and later play back unchanged.

## 1.6.4

- Press **Pause/Break** or use **Pause** and **Resume** in the in-game menu. In multiplayer only the host pauses, and play resumes after two minutes. A pause no longer opens the disconnect window.
- The online host keeps Rush and Maverick army, color, start and team selections when returning to the same lobby. A lobby refresh no longer switches the host back to an older map.
- AI superweapons aim at the largest group of enemy units and buildings, across all opponents.
- GLA AI fills its tunnels with its strongest units and a worker, then launches the Sneak Attack. They come out together at the new tunnel, and the worker digs another Tunnel Network there. While that tunnel stands and the fight goes well, more units follow through it. The raiders split up and go for aircraft on the ground and working supply units first.
- GLA AI sends Rebels to the oil derricks on its side early and builds a Tunnel Network beside each derrick it holds. It starts the capture research as soon as it sees a free derrick and trains missing Rebels sooner.
- GLA AI uses its tunnels as one network: when an outlying tunnel comes under attack, idle units at home travel through the network and the healthy ones come out there. Units healing inside stay. Stealth GLA AI prefers Quad Cannons.
- Air Force AI builds ten Raptors before any Stealth Fighter, and Stealth Fighters only after seeing enemy units use tunnels. Against Stealth GLA it holds its Spy Satellite only while a Stealth Fighter with Bunker Busters is ready.
- Saved games keep the AI's plans, such as a running Sneak Attack raid or Raptor strike.
- On Hostile Dawn, King Raptors gather before strikes and fly around known anti-air. With four or more ready, pairs hit several Quad Cannons or Gattling Tanks at the same moment. Two Raptors attack an Emperor or Overlord, one an ordinary tank. The pocket skips barracks.
- On other maps with at least three players per team, the Air Force AI adds the same Raptor wing from minute 10, once its base stands: up to twelve Raptors next to its ground army, with paired strikes on anti-air. Starting it earlier left the base open on Defcon 6.
- Flanks keep mobile anti-air near the pocket entrance and spread the rest across the oil approaches. Surplus vehicles advance, and Tank Hunters can occupy nearby bunkers.
- After a desync the game writes a report of about 66 MB to the Debug folder. Only the newest five are kept now.
- Replays from 1.6.2 and later play back unchanged. Replays from 1.6.1 and older go out of sync.

## 1.6.3

- On Hostile Dawn, place an Air Force General in the corner between two allies on a three-player team. Maverick and Rush automatically coordinate the pocket and flanks. You can play any of the three roles yourself.
- The pocket builds King Raptors, patrols friendly airspace and attacks in pairs. Against GLA, Stealth Fighters use Bunker Busters and the Raptors target the same tunnel to catch the evacuation. Air Force reserves Spy Satellite to maintain detection on Stealth tunnel approaches.
- Flanks contest oil derricks, provide anti-air cover, intercept capture infantry near held oil and support Raptor strikes. The AI can share a flank supply once its owner has a second source and enough cash.
- Air Force prioritizes targets already engaged by allies, checks the approach before raiding exposed airfields and keeps a reserve. Raptors turn back if they spot new anti-air defenses on approach.
- GLA limits Radar Vans on every map. It counts queued ones and builds Quads instead of duplicates. Fixed defenses cover the approaches. Infantry can finish capture orders without being reassigned to scouting.
- Online AI slots keep army, color, start and team selections across refreshes and AI changes. The host checks that guests received the same settings.

## 1.6.2

### Team play and replays

- LAN and Generals Online check the simulation profile and tick rate, also with No Rush off.
- Random starts favor nearby teammates and keep manually selected positions.
- Maverick and Rush allies share targets, assemble for timed attacks, help threatened allies and divide supplies. They adjust production to scouted threats and send damaged units for repairs. Rush can switch to rebuilding after costly raids.
- During No Rush, AI players start mobilizing in the last 30% of the countdown, up to three minutes. Base defenses wait until the final minute.
- Keep Last Replay and save an extra copy with the date, map, version, No Rush duration and armies grouped by team. Set AutoNameReplays to no in Options.ini to disable automatic naming.
- Hold Alt during replay playback with the player list enabled to see spending, estimated army value and the latest AI decision alongside income.

### No Rush

- Hosts choose No Rush in the Skirmish and LAN lobbies, and when creating a Generals Online game. The choices are Off, 5m, 10m, 15m, and 20m.
- While the countdown runs, hostile attacks and captures against a player's units and buildings in their starting base are blocked. You can scout enemy bases and fight in neutral territory. Scouts inside an enemy base can be attacked by that base's defenders.
- AI armies prioritize supplies and renewable income, then prepare defenses in the final minute based on their scouting. They keep their Command Centers for the whole match.
- Online guests confirm the host's rule before the match can start. Use matching versions on both sides of a LAN match.

### Rush AI

- Added Rush AI as a selectable opponent. Its openings use both armies when the opponent faction is known.
- Rush AI fields Humvees with Missile Defenders, uses Chinese Helix or War Factory openings by matchup, and pressures early with GLA Technicals.
- Outside No Rush, Rush AI sells its Command Center once it has enough builders and a supply site. Loaded Humvees use passenger weapon range and a clear withdrawal path to kite.

### AI openings and economy

- AI players build defenses where the closest enemies enter their base, for example at the side ramps on Defcon 6. Before, these defenses followed path markers that many maps do not have.
- AI players keep their buildings and defenses on the level of their base, if there is space. In small bases, such as the top and bottom of Defcon 6, they built many of them down in the open.
- GLA AI starts with a Supply Stash. USA and China AI start with power, send the second dozer to build the barracks, and use the first dozer for the first Supply Center when power is ready. A safe second supply inside the base can support another early Supply Center.
- AI construction safety ignores harmless effects such as Spy Satellite markers. One of these markers prevented a China ally from building in its own base on Defcon 6.
- Maverick armies invest in renewable income as the match progresses, using hackers, Supply Drop Zones, or Black Markets according to faction.
- Starting a new skirmish or an online match with one human player refreshes the random seed.

## 1.6.1

- AI players share the supplies of a map better with their allies. They no longer build at supplies that an ally uses or that are in the base of an ally. Supplies outside of the bases are free for everyone. If an ally has no worker left and no building that can produce one, the AI may use the unused supplies in that base.
- AI players no longer build supply centers next to enemy bases. They only use supplies that are not much closer to an enemy than to their own team.
- A Maverick Army AI that runs out of supplies saves its money for the next supply center, instead of spending it on units and defenses first.
- AI players always find a place for the supply center in their own base. In a crowded base they could end up without one for the whole match, which also blocked all their other buildings.
- Replays of online matches contain the AI players, so they can be watched. Online replays with AI players from older versions stay unusable.
- What a Maverick Army AI knows about enemy buildings no longer depends on the settings and the frame rate of each PC. This made replays go out of sync and could do the same to online matches.

## 1.6.0

- "Load Game" also works in online lobbies that record statistics.
- The player list in the lobby shows all AI players, including Maverick Army, without scrolling.
- After a lost connection in an online match, all players return to the lobby list and are told that the match was saved and how to continue it.
- Linux download (Flatpak).
- Multiplayer savegames: save a match in the quit menu, then continue it with "Load Game" in a lobby. The save is copied to every player who needs it. In the online lobby this only happens in lobbies with a password.
- Custom maps are copied to the other players in the lobby, before the host starts the match. If a player has a different version of the map, that version is moved to the `MapBackups` folder in the user data of the game.
- If the connection to a player is lost, the match is saved automatically. After the score screen, the host's LAN lobby reopens with this save and the other players join it again.

Multiplayer savegames are tested on Windows, over LAN and in the online lobby, and between Windows and Linux. They are not tested on macOS yet.
