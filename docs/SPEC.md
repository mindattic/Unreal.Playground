---
layer: spec
status: living
---
# Unreal.Playground — Product specification

> The complete product, written down before it is built (owner, 2026-11-30, MAT-T360). Every epic, feature and
> story the finished product will have is listed here, built or not. The ticket tree mirrors this file one to one:
> every ID below is a ticket. Nothing gets built unless it is here, and anything taken out of here is closed wont-do
> in the tree. `docs/RELEASE.md` says which part of this the current milestone delivers.

## 1. Product definition
Place in the ecosystem (`docs/ECOSYSTEM.md`): a product, one of the studio's games.

An Elden Ring-style action vertical slice in Unreal Engine 5.8 (C++, project `UnrealSoulslike`): you wash up on a
Hebridean island, fight through its bestiary and fell two bosses, the Callanish Warden and Morrigan of the Mire. It is
for the owner (and friends, in co-op) as a complete, polished slice and as the test bed where gameplay mechanics were
proven. The finished product is that one island, framed by a title screen, pause menu and ending, playable alone or by
two to four players over a listen server, shipped as an internal Shipping package in
`<Release folder>\Unreal.Playground`.

## 2. Scope boundary
### 2.1 In the product
- One island, `Lvl_Isle`, with five biomes, sea, islet and broch; sky, weather and fire.
- The Elden Ring combat kit shared by the player and every enemy (no stamina).
- A seven-type bestiary (six built plus the Silver Soldier) and two bosses.
- Stealth, grapple, wall running, shadow melt, swimming, a mech and a star fighter.
- Sites of Grace, runes, flasks, exploration rewards.
- A title screen, pause menu and ending.
- Co-op for two to four players on a listen server, by the same rules for everyone.
- Build, run, package and deploy scripts, headless mode and in-game capture for every run.

### 2.2 Never in the product
- **The C# (UnrealSharp) twin and the C++ vs C# benchmark** (`CSharp/`, `tools/compare.ps1`; UNR-T8, T105, T106):
  frozen; the product is the C++ build.
- **The bunny mascot and its Mario-style moveset** (UNR-T86, T111, T112, T113): a platformer, not a souls slice
  (dropped 2026-11-27).
- **More island, bosses or enemy types** beyond Lvl_Isle, the two bosses and the seven bestiary types: the product
  is one island, not a full game.
- **New traversal or vehicle systems** beyond grapple, wall run, shadow melt, swimming, the mech and the star
  fighter.
- **Stamina** (removed, UNR-T59), **the umbrella and grapple slingshot** (removed, UNR-T48).
- **PvP** and **dedicated servers**: co-op is a listen server, players never fight each other.
- **Live Niagara Fluids fire** (`souls.Fire.Fluid 1`): corrupts memory on UE 5.8; the baked flipbook fire is the
  fire.
- **Soaks, nightly runs and ever-growing demo flags.**
- **Store release** (Steam, Epic): the package is internal.

## 3. Users and roles
- **The owner**: plays the Shipping package end to end and signs off each milestone.
- **A co-op friend**: joins the owner's island from the title screen.
- **Automation** (agents, scripts): boots straight into `Lvl_Isle` under `--headless` or a `-XxxDemo`/`-XxxShots`
  flag, skipping the title screen, and reads the capture output.

## 4. Requirements
Status is **built** (closed ticket, with evidence) or **MS-n**: the milestone in §7 that delivers it. Every unbuilt
story is approved and prioritised in build order; the planner splits a story into tasks when the queue reaches it.

### E1. Island world — UNR-T152 — built
#### F1.1 Island and biomes — UNR-T153 — built
- **Lvl_Isle island** — UNR-T154 — built. As a player I explore one island from the beach through machair dunes,
  woodland, a ruined keep, a peat marsh and heather highland to a clifftop stone circle. Evidence: 7e9d719, eeb1f38,
  31eca47.
- **Shore dressing** — UNR-T61 — built. Pebbles, shells and dead fish along the shore.
- **Wildlife** — UNR-T36 — built. Scuttling crabs and washed-up fish (`SoulsWildlife`).
- **Ship graveyard** — UNR-T63 — built. Wrecks round the landing bay and the rowboat you came ashore in (05a2bcd).
- **Boulders and ruins** — UNR-T62 — built. Boulders, ruin fragments and bushes across the island (6c7cdbe).

#### F1.2 Sky, weather and fire — UNR-T155 — built
- **Day/night cycle** — UNR-T39 — built. A short day; night is a dark, playable purple (fb28778, 33ff5ce).
- **Weather** — UNR-T79 — built. Rain fronts drift in on the wind, the ground turns wet, gusts tear leaves (a1980d2).
- **Torches** — UNR-T40 — built. Enemies carry torches; wall torches can be picked up, wielded and thrown.
- **Field fire** — UNR-T41 — built. Open flame ignites grass and spreads, as baked flipbook fire (2ff3a41).

### E2. Souls combat — UNR-T156 — built
#### F2.1 Knight combat kit — UNR-T157 — built
- **Combat kit** — UNR-T12 — built. Combo, heavy, roll, parry and riposte, backstab, poise, lock-on and flasks,
  shared by the knight and every enemy (91f38f1).
- **Blade-true hits** — UNR-T57 — built. A hit lands where the blade crosses the body, mid-swing (36ec61c, 0c768fb).
- **Blood** — UNR-T56 — built. Arterial spurts, mist, drops and ground decals (c905b2d).
- **No stamina** — UNR-T59 — built. Every move is always available (d996e96).
- **Pad and keyboard controls** — UNR-T47 — built. The keyboard mirrors the Elden Ring pad layout (02859f9).
- **Character roster** — UNR-T85 — built. Cycle between the melee knight and the gun-wielding Ranger (5462703).

#### F2.2 Enemies and bosses — UNR-T158 — built
- **Bestiary** — UNR-T67 — built. Six enemy types with their own AI, placed by biome (091f47d).
- **Patrols** — UNR-T26 — built. Patrollers meet, chat and part ways.
- **Ambush and fear** — UNR-T15 — built. Unaware enemies are shocked by an ambush and open to crits.
- **Brace and impale** — UNR-T14 — built. Bracing at the right moment impales a leaping enemy.
- **Morrigan of the Mire** — UNR-T16 — built. A shadow boss that melts into a pool and erupts behind you
  (`SoulsShadowBoss`).
- **Callanish Warden** — UNR-T159 — built. The stone-circle boss with a boss bar, an ember phase two and GREAT ENEMY
  FELLED (91f38f1, 6d949ae, 111de3b).

#### F2.3 Elden Ring trappings — UNR-T160 — built
- **Sites of Grace and runes** — UNR-T161 — built. Grace refills flasks and respawns enemies; runes are lost on
  death; YOU DIED (`SiteOfGrace.cpp`, `SoulsHUD.cpp`).
- **Exploration rewards** — UNR-T19 — built. Golden Seeds and Crimson Tears glint off the beaten path
  (`SoulsPickup.cpp`).

### E3. Traversal and stealth — UNR-T162 — built
#### F3.1 Stealth — UNR-T163 — built
- **Crouch and crawl** — UNR-T27 — built (f3cd2d1). **Tall grass** — UNR-T43 — built. **Whistle lure** — UNR-T44 —
  built.

#### F3.2 Traversal — UNR-T164 — built
- **Grappling gun** — UNR-T70 — built (efb7298). **Wall running** — UNR-T77 — built (5cb0068). **Shadow melt** —
  UNR-T71 — built (0b7fad6). **Swimming** — UNR-T17 — built.

#### F3.3 Vehicles — UNR-T165 — built
- **Mech** — UNR-T68 — built (41bd8b9). **Star fighter** — UNR-T69 — built (fa9ff09, 4e4fbc1).

### E4. Tooling and capture — UNR-T166 — built
#### F4.1 Build, run and deploy — UNR-T167 — built
- **Headless mode** — UNR-T87 — built. `--headless` through Unreal.Shared's plugin; `tools/run.ps1 -Headless`
  (ba175ef).
- **Shared run menu and packaging** — UNR-T168 — built. `run.ps1` on the shared run menu; `tools/package.ps1`
  packages DebugGame and Shipping (13e3fa8).

#### F4.2 In-game capture — UNR-T169 — built
- **Record and preview runs** — UNR-T170 — built. Every run records in-game, demo shots go through capture,
  `-Preview` opens a preview set (UNR-T118..T124).

### E5. Complete game loop — UNR-T129 — MS-12
#### F5.1 Title and pause menus — UNR-T133 — MS-12
- **Title screen** — UNR-T142 — built (UNR-T186). As a player I start at a title screen (New Game / Quit) over an
  island flyover.
  - Given a normal launch, when the game boots, then the title screen shows; given `--headless` or any demo flag,
    the game boots straight into `Lvl_Isle`.
  - New Game is wired in C++ (`ASoulsGameMode::ShowTitleScreen`/`StartNewGame`, `UTitleScreenWidget`,
    `ATitleScreenCamera`); the WBP_TitleScreen Blueprint that draws the buttons is still editor/content work, out
    of scope for this repo's text-only agents.
- **Pause menu** — UNR-T143 — MS-12 — built in C++ (`UPauseMenuWidget`, `ASoulsGameMode::OpenPauseMenu`), not yet
  played by hand. As a player Start/Esc pauses the game with Resume, Rest at last Site of Grace, Quit to title and
  Quit game, navigable by pad and keyboard.
  - Given the title screen or a dead player, when I press Start/Esc, then no menu opens; given the menu is open, the
    same keys close it.
  - Given no grace found yet, a boss fight, or a knight mid-action or off the ground, then Rest is greyed out.
  - Both quits save nothing: the game has no save yet.

#### F5.2 Ending — UNR-T134 — MS-12
- **Ending after both bosses** — UNR-T144 — MS-12 — built in C++ (`ASoulsGameMode::StartEnding`, `UEndingWidget`), not
  yet played by hand. As a player, felling both bosses plays a closing banner and a credits roll built from the
  SourceArt CREDITS files, then returns me to the title screen.
  - Given both bosses are felled, in either order, when GREAT ENEMY FELLED has faded, then the island pauses and the
    closing banner and credits play. From the last blow I can't be hurt; if I died in the same moment, the win stands.
  - Given the ending, when I hold Esc, Space or Enter (A, B or Start on a pad), then it skips to the title screen.
  - Given `-tour`, `--headless` or any demo or shots flag, then the ending doesn't play.
  - `tools/build_credits.ps1` runs before every build and copies every CREDITS file into
    `Source/UnrealSoulslike/Souls/SoulsCreditsText.inl`, so a packaged game has them.

#### F5.3 Playthrough pass — UNR-T135 — MS-12
- **Full Release playthrough** — UNR-T145 — MS-12. The Shipping package is played with capture from title to ending;
  every crash, soft-lock, broken prompt or visual bug found becomes a fix task here.
- **Exhaustive bughunt** — UNR-T115 — MS-12. Every confirmed bug in the repo is found and fixed before the
  playthrough is signed off (moved here from the dissolved "Bug fixing" bucket, MAT-T462).
- Order: the playthrough requires the menus, the ending, the grapple and the Silver Soldier (UNR-T133, T134, T136,
  T137).

### E6. Combat complete — UNR-T130 — MS-12
#### F6.1 Grapple animation — UNR-T136 — MS-12
- **Grapple beats** — UNR-T45 — MS-12. As a player the grapple shows throw, reel, haul and land animations with
  their timing.

#### F6.2 Silver Soldier enemy — UNR-T137 — MS-12
- **Silver Soldier** — UNR-T84 — MS-12. As a player I meet a seventh bestiary type, the CC-BY Silver Soldier, with
  tuned stats and credit. Tasks: UNR-T99 convert the asset, UNR-T109 retarget and blueprint, UNR-T110
  `ASoulsMonster` subclass and credit.

### E7. The slice ships — UNR-T131 — MS-12
Stable DebugGame and Shipping packages on R:, only the shipping game's code in the repo, and docs that describe the
game as it plays.

#### F7.1 Release packages — UNR-T139 — MS-12 (requires the playthrough pass, UNR-T135)
- **Package in the Release folder** — UNR-T127 — MS-12. Shipping lands and starts at
  `<Release folder>\Unreal.Playground`.
- **Shipping performance baseline** — UNR-T146 — MS-12. Frame time and memory along the route are written to
  `docs/PERFORMANCE.md`; any hitch over 50 ms becomes a fix task.

#### F7.2 Only the shipping game's code — UNR-T140 — MS-12
- **Remove unused pre-pivot classes** — UNR-T147 — MS-12. The KayKit-era classes and unused template variants are
  gone; the build is clean.

#### F7.3 Docs match the game — UNR-T141 — MS-12
- **Rewrite DESIGN.md** — UNR-T148 — MS-12. `docs/DESIGN.md` describes the slice as it plays.

### E8. Co-op slice — UNR-T171 (requires E7, the 1.0 release) — MS-116
#### F9.1 Host and join — UNR-T172 — MS-116
- **Host from title** — UNR-T173 — MS-116. As a player I choose Host on the title screen to open my island to up to
  three friends on a listen server.
  - Given the title screen, when I choose Host, then I spawn on the beach and others can join.
- **Join from title** — UNR-T174 — MS-116. As a player I choose Join and enter the host's address, so I land on the
  host's beach.
  - Given a host running, when I join, then I spawn on the beach in the same world state.

#### F9.2 Shared-world parity — UNR-T175 — MS-116
- **Combat replicates** — UNR-T176 — MS-116. As a remote player my combos, heavies, rolls, parries, poise breaks and
  flasks resolve exactly as for the host.
- **Enemies fight everyone** — UNR-T177 — MS-116. As any player the bestiary, the Silver Soldier and both bosses
  perceive, target and fight me by the same server rules.
- **Traversal replicates** — UNR-T178 — MS-116. Grapple, wall run, shadow melt, swimming, crouch and crawl look and
  behave the same on every screen.
- **Shared vehicles** — UNR-T179 — MS-116. Any player can pilot the mech or the star fighter, and everyone sees it.

#### F9.3 Co-op death and progress — UNR-T180 — MS-116
- **Co-op respawn** — UNR-T181 — MS-116. A player who dies respawns at the last Site of Grace while the others play
  on; resting at grace refills every player.
- **Shared ending** — UNR-T182 — MS-116. Felling both bosses plays the ending for every player and returns everyone
  to the title screen.

#### F9.4 Co-op polish and release — UNR-T183 — MS-116
- **Two-player playthrough** — UNR-T184 — MS-116. Two players play the Shipping package from title to ending; every
  crash, desync or broken prompt is fixed; README and DESIGN.md describe co-op as it plays; the owner signs off.

## 5. Non-functional requirements
- **Platform:** Windows, UE 5.8, C++ only; gamepad first, keyboard and mouse mirror it.
- **Performance:** the Shipping package holds frame rate along the route, no hitch over 50 ms (UNR-T146).
- **Content:** `.uasset`/`.umap` come from the `tools/` builders or the editor, never hand-written; art is CC0 or
  credited CC-BY under `SourceArt/`.
- **Testability:** every mechanic keeps an offscreen check flag that screenshots it and logs PASS/FAIL; automation
  boots straight into `Lvl_Isle`.
- **Networking:** listen server, server-authoritative damage and AI; no PvP.

## 6. Interfaces and dependencies
- **Platform, by concern (ECOSYSTEM.md 2.1):** engine kit Unreal.Shared; shipping MindAttic.Deploy + the shared run menu; capture MindAttic.Media.Capture.
- **Unreal.Shared** (`../Unreal.Shared/Plugins`): the `MindAtticShared` plugin's `--headless` mode and
  `tools/Start-Headless.ps1`.
- **MindAttic.Media.Capture** (`../MindAttic.Media.Capture/unreal`): in-game recording, shots and markers; output in
  `R:\MindAttic\Media\Capture\Unreal.Playground`.
- **MindAttic.Agency** shared run menu (`Invoke-AppRun`, `Write-RunBat`) and deploy to `<Release folder>\<repo>`.
- **Unreal Engine 5.8** at `D:\Games\UE_5.8`.

## 7. Release sequence
1. **MS-12 — Unreal.Playground playable polished vertical slice** (active, `docs/RELEASE.md`): E5 Complete game
   loop, E6 Combat and enemy polish, E7 Stability and release (its release packages and playthrough are the
   milestone's polish and release), E8 Code and docs cleanup.
2. **MS-116 — Unreal.Playground co-op slice** (planned, last): E9 Co-op slice, ending with F9.4 Co-op polish and
   release. When it is reached, the product is finished.

## 8. Change log
| Date | Change to scope | Ticket |
|---|---|---|
| 2026-11-30 | Specification written from README, BIBLE, DESIGN, docs, code and the ticket history; built epics E1-E4 recorded; co-op (deferred by the 2026-11-27 charter, documented in AGENTS.md and DESIGN.md) becomes the final milestone MS-116 | MAT-T373 |
| 2026-11-30 | MAT-T462 single-source pass: buckets dissolved: UNR-T132 Code and docs cleanup (its features moved under UNR-T131) and UNR-T138 Bug fixing (bughunt UNR-T115 moved to the playthrough pass UNR-T135); UNR-T130, UNR-T131, UNR-T140 renamed; requires added: playthrough after menus, ending, grapple and Silver Soldier; packages after playthrough; co-op after the release; co-op polish after its features | MAT-T472 |
