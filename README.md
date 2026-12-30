# Red Frontier

A real-time strategy game about settling Mars, written in C++20 without a game engine.

## Download and play (Mac)

1. Open the [latest release](https://github.com/jringeisen/red-frontier/releases/latest) and click the file ending in `-mac.dmg`.
2. Open the downloaded file and drag the rover onto **Applications**.
3. Start **Red Frontier** from Applications. macOS asks once whether you want to open it, because it came from the internet: click Open.

You need a Mac with an Apple chip (M1 or newer) and macOS 13 or newer. The app is signed and checked by Apple. There is no
Windows version yet.

**Current state: version 0.8.0 is the one to download. New in it: a story in six chapters that always shows the next goal, schools and
clinics for the city, shared games as one team, and a ship of your own that you launch to Titan.** A playable way from Earth to Mars, Mars terrain, camera, rovers, crews in space suits, gathering,
building, power (solar and nuclear), the needs of people, ages that change how a colony looks, research, day and night, dust storms, meteors, computer rivals,
fog of war, key sites, winning and losing, a small map, information cards, sound effects, menus, saved games
and matches for 2 to 4 people over a network. There is no music. The Mac app of version 0.8.0 is signed and checked by Apple.

![The main menu](screenshots/menu.png)

![The story: a city that people left](screenshots/story.png)

![The launch from Earth](screenshots/launch.png)

![The ship to Titan leaves a green Mars](screenshots/titan.png)

![A match](screenshots/match.png)

![A meteor strikes](screenshots/meteor.png)

![Green spreads as the air thickens](screenshots/green.png)

![A city once the air can be breathed](screenshots/city.png)

![The Ice Cap, one of four regions](screenshots/ice-cap.png)

![A small colony](screenshots/colony.png)

![A crew at work](screenshots/crew.png)

![Night](screenshots/night.png)

## Build and run (macOS)

Needs CMake, Ninja, glslang and SPIRV-Cross (`brew install cmake ninja glslang spirv-cross`)
and Xcode's command line tools. The other libraries are in `third_party/`.

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
build/red_frontier
```

Useful options: `--rivals 2 --difficulty hard --seed 7` (start at once on map 7 instead of choosing on screen), `--region 0..3` (with it: Open plains, Dust Belt, Ice Cap, Crater Field), `--load FILE`, `--host`, `--join ADDRESS`, `--home DIR` (keep saved games and settings there), `--units 500` (a crowd), `--help` (all options).

## How to play

### From Earth to Mars

New in version 0.3.0. Your first match alone begins on Earth: five short scenes tell why people leave, then you fly the
rocket up, steer across to Mars and land. About three and a half minutes in all.

- **Story**: runs by itself in about 40 seconds, or goes on with Space or a click. The scenes are drawn live, like the game itself: Earth from space with
  cities glowing on its night side, a city that people left, overgrown with ivy and grass, a dry lake with a stranded ship and pumps that stand still, a crowd
  before the rocket at sunset, and the four who go.
- **Launch**: Space starts the engines. Follow the green path as it bends, with **A** and **D**. When the first stage is
  empty, Space drops it (after 6 seconds it drops by itself). Leave the path and the rocket is lost: try again, as often as you like.
- **Trip**: keep Mars in the ring with A and D. Off course it only takes longer.
- "Skip" at the top right jumps to the next part, and **Esc** offers to skip everything.
- "Begin" on the start screen chooses: on Earth, at the landing, or on Mars. The story is told once by itself; after the
  first landing, matches begin on Mars unless you choose otherwise. Shared matches always do.

The numbers are in `data/voyage.ini`.

### Landing the ship

Bring the ship down inside the green circle.

- Hold **Space** (or W) to fire the engine. **A** and **D** (or the arrows) lean the ship, and the engine then pushes it that way.
- Let it fall, and brake when the falling speed turns yellow. A line above the instruments says what to do next.
- **Clean** (falling at most 3 m/s, 2 m/s sideways, upright): 40 extra metals. **Rough** (up to 7 and 4.5 m/s): no extra, no harm.
- Outside the circle or harder than that, the ship is lost and you try again, as often as you like. It never ends the game.
- **Esc** pauses, and skips the landing if you wish.

The colony always stands at the middle of the circle, wherever in it you came down. The numbers are in `data/landing.ini`.

### The colony

A line at the top left always shows the **next goal** and why it matters. Click it for all goals of the chapter, with a tick
for what is done; the arrow in its corner folds it down to the chapter and the year.

The story has a chapter for every age: Landing (2091), Outpost, Colony, Terraforming, City and Space. A card tells when a new one
begins. The calendar moves on a year with every day, and faster while the air thickens: about a century passes until it can be
breathed. Goals are worked out from the state of the game, so older saved games find their place by themselves. The City
chapter ends with 150 people, and the last one with a ship of your own, ready to go on to Titan. You give the word, fly it up
yourself, and see what became of Earth and Mars. After that Mars goes on for as long as you like. Titan itself cannot be played.

1. Your 4 people have oxygen for 10 minutes. Send rovers to gather: select some, right-click the
   brown regolith heap or the dark metal rocks. Two people in suits get out, dig, carry the pieces
   back by hand and drive home when the rover is full. They keep going by themselves. Order the
   rover away and they hurry back in first (about 2 seconds).
2. Build a **solar field**, then a **greenhouse** (ice + power + 2 people = oxygen).
3. Put an **ice extractor** on the ice so the greenhouse never runs dry.
4. Solar fields stop at night, but homes need heat then. Build a **battery** or two before the first
   sunset (4 minutes in). A dust storm cuts solar power to a fifth and slows rovers; it is announced
   40 seconds ahead.
5. Press **T** for ages and research. The next age needs buildings, people, supplies and later
   research, and opens new buildings:

| Age | Opens | Looks |
|---|---|---|
| Landing | Solar field, battery, ice extractor, greenhouse, storage | Buildings on bare ground |
| Outpost | Refinery, habitat dome, rover garage, research lab, drone pad, water pump | Trodden yards, lamps along the pipes |
| Colony | Landing pad (new people come twice as fast), nuclear reactor (150 kW by day, night and storm), four more things to study | Paved streets, a mast with your flag |
| Terraforming | Atmosphere plant | The air of the planet thickens fastest now |
| City (only once the air is at 100%) | School, clinic, orchard, marina, airport; five more things to study: farms grow 50% more, trucks load 50% more, trucks and drones go 20% faster, homes hold 50% more people, new people come 50% faster | Houses, streets and trucks, as described below |

6. A **habitat dome** brings new people, one every 45 seconds, while there is oxygen to spare.
   A **refinery** turns regolith into metals; a **storage** is a nearer place to unload and holds more.

   A **drone pad** builds cargo drones (up to 12 beside your rovers). They gather like rovers, but fly straight over
   cliffs, craters and buildings and winch their load up without a crew. Near home one earns about three quarters of a
   rover, far away about as much, and more where rovers must drive a long way round. Each one at work uses 2 kW, a dust storm keeps them
   on the ground, and they cannot claim key sites. Building and repairs they have to learn (Flying crews, see below).

7. From minute 10 on **meteors** fall near colonies, for each about every 4 to 8 minutes. A ring shows the place
   12 seconds ahead. Buildings that are hit stop until rovers have repaired them (select rovers, right-click the building;
   it costs nothing but time). Rovers in the ring lose their load. The lander is never damaged.

**Neighbours**: some buildings work better when they stand within 12 m of certain others, from edge to edge. One of them is
enough; a second changes nothing.

| Building | Beside | Gains |
|---|---|---|
| Greenhouse | Ice extractor or water pump | 25% more food and oxygen |
| Refinery | Storage | 25% more metals |
| Homes | Greenhouse, orchard, school or clinic | Room for 25% more people, unless a refinery, reactor, garage or airport is just as near: too loud |

While you hold a building, thin frames show where it would be good (green) or bad (orange) to stand. Lines and labels show what
you would gain or lose before you click, with a soft tick, a tone higher for each further neighbour. The card of a building says
what it gains and thanks to whom. The numbers are in `data/buildings.ini` and `data/colony.ini`.

**Two ways.** In each of four ages the lab offers a pair of studies. Take one, and the other is closed for the rest of the game:

| Age | One way | Or the other |
|---|---|---|
| Outpost | **Field camps**: storages can stand anywhere you have explored. They work without a pipe; nothing else can be connected to them | **Flying crews**: drones also build and repair, over any ground |
| Colony | **Open pits**: extractors also dig regolith and metals, half as fast as ice, until the deposit is used up | **Trade charter**: every supply ship takes one more order and brings one more offer |
| Terraforming | **Wild planting**: plant anywhere you have explored. Plants spread sooner and can add twice as much air | **Overdrive**: a switch on each atmosphere plant, for twice the air with twice the power and ice |
| City | **Tall town**: homes hold 50% more, but neighbours no longer matter to them | **Garden town**: homes beside trees or water hold 50% more, on top of what neighbours give |

The pairs are at the top of the research panel (**T**), joined by "or"; what you have chosen stands beside the word "Research".
Nothing forces you to choose, but both sides count as studies, which the later ages ask for. Computer players choose, too, not always the same.
Farm machines, Big tippers and Highways are no longer offered; games that have them keep them. The numbers are in `data/tech.ini`.

**The supply ship.** From the Outpost age on, a ship from Earth lands every second dawn, about every 16 minutes. The time between
two ships is a *window*. The game stops at that dawn and shows one card:

- **What came and what happened** since the last ship.
- **The forecast**: what is coming on the last day before the next ship. Dust season, meteor shower (it aims where buildings stand
  closest), cold spell (buildings need two and a half times the heat) or, in the City, a bad harvest (farms give half, and food pays twice as well). The first window
  is always quiet. From Terraforming on, two can come together.
- **Offers** for the next ship. Order one; from the City age on, two (with the trade charter one more). You pay at once and can take it back until the ship lands.

| Offer | Costs | What it does |
|---|---|---|
| Settlers | Food | 8 people, 4 more with each age, if there are homes for them |
| Reactor kit | Food | One reactor to place without cost, even before its age |
| Seedlings | Food | 40 squares of plants without cost, 20 more with each age |
| Guest scientists | Food | The lab works twice as fast until the next ship |
| Survey | Regolith | Shows the land within 300 m |
| Storm crews | Metals | Dust does not slow work outside, until they have worked through one dust season |

Prices rise with each age. Only what is of use is on offer. **Each relay mast you hold adds one offer.** A line at the top left
says when the ship comes, what it brings and what the forecast is; click it to order later. "Save and stop" ends the session there, and
"Continue" in the main menu says where you were. In a shared game nothing stops: everybody has the card and orders for their own
settlement. The numbers are in `data/windows.ini`.

**Regions of Mars.** Under "New game" you choose where to land; in a shared game the host does.

| Region | What is different | What to do about it |
|---|---|---|
| Open plains | Mars as usual | |
| Dust Belt | Storms come twice as often, last longer and leave no sun. Rovers bring 70% more regolith at a time | Reactors can be built from the Outpost age on, for 60% of the price: save up for one |
| Ice Cap | Shorter days. Rovers bring twice as much ice, but only 60% of the metals | Supply ships come from the first dawn on and take two orders. Earth takes ice as payment, and always sells metals |
| Crater Field | Three times as many meteors. Rovers bring only 60% of the metals from the ground | Every meteor leaves 240 metals, and rovers bring two and a half times as much from there |

Each has its own ground and sky. At first only the Open plains can be chosen. The first city you reach in a region and the first
ship you launch from it each open one more, and you pick which. Your saved games count, too. The numbers are in `data/regions.ini`.

**The settler ship.** From the City age on every second ship brings up to 60 people of its own accord. It is announced one ship ahead, on
the card, in the line and among the goals, together with what is missing: homes, a school, a clinic or another kind of food. As many stay
as there is room for; the rest fly back. In a shared game every city gets its own 60. People also still come one by one in between.

**Practice placing** in the main menu is only that: everything is free and stands at once, nobody needs anything, no storms, no goals,
and nothing is saved. A building stays in your hand until Esc or a right-click. Esc or F10 opens the menu, which leads back.

Buildings within 50 m of each other join up by pipes. A building with no way back to the lander is
cut off and does nothing. With too little power everything that needs it slows down equally.
People need oxygen, water (they melt ice), food and warmth. After 30 seconds without oxygen, 60 in the
cold, 90 without water or 150 without food, they start to die. If all are lost, a relief crew of 2 lands.
Greenhouses and refineries leave a small reserve of ice and regolith for you to build with. Refineries leave more when you have metals
enough: regolith worth half of the metals in store.

### Air, plants and rain

All colonies breathe life into one atmosphere: greenhouses a little, plants outdoors more, atmosphere plants most.
The meter above the build menu shows how far it has come and what the next change brings: **moss**, clouds,
**bushes**, rain, **trees**, thunderstorms.

- Plant from the row under the meter, or with **V**: click a square, or drag over an area and let go. The squares and what
  they cost together are shown first; if you cannot pay for all, those nearest to where you began are planted. Shift keeps
  planting, a right-click takes the area back. It costs ice and regolith, and needs one of your own buildings within 80 m.
- Plants grow, spread by themselves to ground that suits them, and give air and some oxygen. Bushes may take the place of
  moss, and trees that of both. At night they grow more slowly, in rain faster. Dust storms set young plants back.
- **Grass** comes up by itself from 5% air: first in patches on low ground and beside water, until at 30% it covers about four fifths of
  the land. It is free, belongs to nobody, and gives neither air nor oxygen. When and how much is in `data/climate.ini`, `[grass]`.
- Rovers drive over plants. A building clears the ground it stands on.
- Rain dims solar fields a little, a thunderstorm much more and slows work outside. Neither damages anything. Dust storms get rarer and weaker.
- At **100%** the air can be breathed. Crews leave their space suits in the rovers, and within a minute every habitat dome gives way
  to family houses, town houses or apartments, with their windows lit at night. New ones are built as houses from then on; homes hold,
  cost and need what a dome did. Residents walk from door to
  door, and the pipes sink into the ground; while you place a building, lines show where they run. **Oxygen is free**: nobody uses the tanks any more, and new people no longer wait for them to fill. Food,
  water and warmth are still needed.
- The rest of the base is refitted at the same time: rovers become **dump trucks** that carry their load in a bed and tip it out, the
  lander a town hall with the old ship on show, greenhouses farms, storages warehouses, batteries substations, refineries factories, the
  rover garage a truck depot and the research lab a university. Only looks and names change:
  everything costs, makes and carries what it did before.
- **Roads** are yours to lay, square by square (8 m), for 5 regolith each: the road button beside the plants, or **L**, then click a square
  or drag from one place to another. A drag goes round one corner at most; red squares show where none can lie (buildings, steep ground,
  rocks, rivers, lake beds, deposits). Squares side by side join up into bends and crossings by themselves, with pavements and lamps. The
  button with the red cross takes them up again, and a building put on a road takes its place. They are for the looks: trucks do not drive faster on them.
- **Atmosphere plants** shut down at 100%. Their crews, power and ice are free for other work, no new ones can be built, and air scrubbers
  are no longer studied. The **City age** can begin: it needs 18 buildings, 24 people, 7 studies and supplies. Computer rivals go there too.
- **A city needs more than homes** (City age). New people wait, and the People display says for what, until there is: from 40 people on
  a **school**, from 60 a **clinic**, from 80 a **second kind of food**. A school or clinic is enough for 100 people, so past 100 you need
  two of each. Farms, fishing boats and **orchards** (they turn ice into fruit) are three kinds; the kinds beside the biggest must cover
  a quarter of what people eat. Nobody dies or leaves for lack of these. Computer players build them too. By day children play in the
  school yard. The numbers are in `data/colony.ini`, `[city]`, and `data/buildings.ini`.
- The **Space age** needs 150 people (in a team 120 for each settlement), 30 buildings and supplies. It opens the **launch site**: one is enough, on a large, fairly level
  place, with 60 kW and 8 crew. The ship grows there from what your stores hold, in this order: the hull (3,000 metals and 1,200
  regolith), fuel (3,500 ice), food for the journey (700), and four volunteers from your city. Everything flows by itself, and a
  reserve always stays at home; **Pause** on the site's card stops the flow. Taking the site down loses nothing that was given. Played by the
  computer it takes 15 to 25 minutes from the finished site to the finished ship. The numbers are in `data/colony.ini`, `[ship]`.
- The **launch**: click the finished ship's site, then **Launch the ship**. Only a dust storm or a thunderstorm makes you wait. **Space**
  starts the engines and drops the first stage; **A** and **D** keep the ship on the green path. Who strays too far simply tries again: the
  ship and its crew are never lost. The flight can be skipped, and the closing pictures too. The city waits meanwhile. Afterwards the
  card of the site offers to fly it once more. Matches against rivals are won as before; a rival may launch a ship of its own.
- A **marina** (City age) stands within 10 m of a lake; rivers and ponds have too few fish. It turns to the water and builds its own
  jetty. Order up to 3 boats there, as you order trucks: they sail out, fish and come home by themselves, and bring 8 food a minute each.
  A lake feeds one boat for every 1,500 m² of water, shared by all colonies: first come, first served. In dust storms and
  thunderstorms the boats stay in harbour and bring nothing. Nobody needs a marina; computer rivals may build one too. The numbers are in `data/colony.ini`, `[boat]`.
- An **airport** (City age, one per colony) needs a long, fairly level place of 24 × 80 m; **R** turns it before you put it down. The
  ground may differ by up to 4 m, and is levelled in the picture only. It costs 600 regolith and 500 metals, uses 30 kW and needs 4 people.
  New people then come by plane in groups, about twice as fast as with a landing pad, but only as many as you have free homes. In between
  a cargo plane brings 80 ice, regolith or metals every two minutes, free; choose which on the airport's card. In dust storms and
  thunderstorms planes wait, and come afterwards. Once an airport works, landing pads rest, use no power and can be taken down, and no new
  ones can be built. Computer rivals save up for one too. The numbers are in `data/colony.ini`, `[airport]`.
- After a win, "Keep playing" goes on with the same planet. Alone, 100% is also the moment you win by air, so that is where the houses are seen.

Rain gathers in the low ground. **Rivers** run after the first shower and **lakes** rise step by step; about 60 mm of rain, three or
four showers, fill everything. The small map shows them. Rivers begin as thin brooks high in the valleys, which run together
and grow on the way down, and they flow on beyond the edge of the map. Brooks are only looks: anyone can cross them, and they give way
to what you build on them.

- Rovers drive through rivers at 60% of their speed, and round lakes. Drones do not care.
- A **water pump** (from the Outpost age) within 20 m of a lake or river brings 45 ice a minute and never runs dry.
- Water never touches a building or cuts a colony, a deposit or a key site off. If you build where a lake would gather, the hint says
  so, and that lake stays lower for as long as you do. Nothing can be built on the bed of a river, even before the rain comes.
- Plants under a lake are gone.

### Rivals and winning

"New game" asks for a map, 0 to 3 computer rivals and a difficulty. The same map number always gives the same map. Against rivals, the first colony to do one of these wins. Without rivals nobody wins: they are milestones, and the story goes on:

- have **80 people**;
- make a full share of the air: as much as one **atmosphere plant** at full power in 30 minutes (two need half the time).
  Greenhouses and plants outdoors count too, but only your own;
- hold **all 3 key sites** for 10 minutes. The flags on the small map show where they are. Whoever has the
  most rovers within 20 m of a mast claims it in 20 seconds. Claiming needs the Colony age, but anyone can
  break somebody else's hold by bringing more rovers.

The last colony left also wins. In a match, if all your people die, a relief crew comes only once; after
that your colony is lost. The panel by the small map shows how far everyone is.

You see only what is near your rovers and buildings. Places you have left stay dim, with rival buildings as
you last saw them. You cannot gather or build where nobody has been.

There is no fighting. Rivals compete for deposits, for ground and for key sites. They give the same commands
as you, pay the same prices and see no more than you do. Difficulty changes how fast they decide, how many
rovers they aim for and how hard they go for key sites. All of this is in `data/match.ini`.

## The Mac app for players

```bash
tools/make_app.sh
```

makes `build-app/Red-Frontier-<version>-mac.dmg` (96 MB). Players open it and drag the rover onto Applications. It holds
everything the game needs, and runs on Macs with an Apple chip and macOS 13 or newer. The script stops if the app would
need a library others do not have, or names a folder of this computer. Nothing is uploaded.

Without a certificate macOS blocks the first start of a downloaded copy; `Read me first.txt` in the image tells players
what to do. To avoid that, sign it with a "Developer ID Application" certificate and let Apple check it. The name on the
certificate is then visible to players. `PROFILE` is a login stored once with `xcrun notarytool store-credentials PROFILE`:

```bash
RF_SIGN_ID="Developer ID Application: NAME (TEAM)" RF_NOTARY=PROFILE tools/make_app.sh
```

With `RF_SIGN_ID` alone the app is signed without a time stamp and nothing is asked of Apple. Apple refuses such a file, so
run the script again with `RF_NOTARY` to send one.

The version number is at the top of `CMakeLists.txt`. The icon comes from `tools/make_icon.py` (Blender), the picture
behind the install window from `tools/make_dmg_background.swift`; both results are in `packaging/`.


### Updates

From version 0.4.0 on, the Mac app can replace itself with a newer version ([Sparkle](https://sparkle-project.org)). It asks once whether it
may look for new versions, then reads `appcast.xml` of the latest release on GitHub about once a day. No details about the Mac are sent.
A new version is only announced at the main menu. Copies up to 0.3.0 have to be replaced by hand once.

For every release: write what is new in `packaging/whats-new.md`, make the image and have Apple check it, then

```bash
tools/make_appcast.sh
```

and publish `build-app/feed/appcast.xml` together with the image, under the tag `vVERSION`. **A release without `appcast.xml` stops all
installed games from finding updates.** The updates are signed with a secret key in the keychain of the Mac that makes them
(account `red-frontier`); the game refuses everything else. Keep a copy of that key in a safe place, never in this repository.

## Saving

Open the menu (F10, the three bars at the top right, or Esc when nothing is selected) and choose "Save game", or
press F5 for the quick save, which has one place and is overwritten each time. The game also keeps automatic copies
every 5 minutes and when you leave a match; the last three stay. "Continue" in the main menu takes up the newest of
all. A loaded game goes on exactly as it would have, with your view, groups and what you remember of the map.
Saves and settings are in `~/Library/Application Support/Red Frontier/Red Frontier`. A damaged file is refused.
Saves from 0.5.0 on can be loaded, older ones cannot. In a game saved before there were supply ships, the first one is announced soon after loading; the same goes for settler ships. In a game saved before there were two ways, all four choices are open, except that a city which already has Tall houses is a tall town. Games from before there were regions go on in the Open plains.

## Playing with others

**You settle Mars as one team.** Everybody has a settlement of their own, but nobody wins against anybody:

- You see everything your partners see. A click on a partner's building tells how it is doing.
- Everybody works on the same air. People count together: 80 for each settlement is a milestone, and the city wants 150 for each. Every settlement needs its own schools, clinics and food.
- The Space age opens with 150 people for each settlement, counted together. **One launch site and one ship serve everybody.** Every
  settlement gives the full amounts, computers too, once it has reached the Space age; the site's card shows how far each one is.
  Four people go in all, from different settlements. Pause holds back only your own supplies.
- Anyone can give the word to launch; computers leave it to you. Everybody sees it, and each flies it, or skips it, on their own screen.
  Mars goes on meanwhile for all.
- Anyone can light an old relay mast. It stays lit for all.
- The panel by the small map shows how many people each settlement has, its chapter, and what it lacks.
- Send supplies: click a building of a partner, then Ice, Regolith or Metals. Each press sends one rover with one load
  from your stores. It drives there, unloads and goes back to its work. A rover that is already loaded can also be
  sent with a right-click on the partner's stores.
- Help to build: select rovers and right-click a partner's building site. They stay until everything near it is done.
- If a settlement loses everyone, help always comes again.
- Computers can fill free places as partners. Matches against computer rivals are for playing alone.


2 to 4 people, each on their own computer with the same version of the game:

1. One chooses "Play with others", then "Host a game", and picks the map and any computer partners.
2. The others choose "Play with others". The game shows up in the list if they are on the same network;
   otherwise they type the address shown on the host's screen.
3. The host presses Start.

- macOS may ask whether to allow incoming connections or to find devices on the network. Sharing needs both.
- Over the internet the host's router must pass on UDP port 47630. This has not been tried. Anyone who knows the
  address can then join until the match starts, and nothing is encrypted.
- Everybody computes the same match; only orders travel. If one computer falls behind the others wait for it.
- Menus do not stop a shared match. If somebody leaves, the computer runs their colony. If the host leaves,
  everybody else can play on alone.
- Nobody can join a running match. To go on another day, one of you chooses "Play with others", then "Continue a game",
  and picks the saved game; the others join as usual. Everybody gets back the settlement saved under their name, or
  clicks a free one in the list. Computers look after the rest until somebody comes back to it.
- Everybody's computer keeps its own copy (every 5 minutes, and when leaving), so anyone can be the host next time.
  A shared game can also be continued alone, with "Load game".

To try it on one Mac, start the game twice (`build/red_frontier --home /tmp/second` for the second) and join `127.0.0.1`.

**Windows:** the code and build files are written for Windows too (Direct3D 12, shaders compiled
with `dxc` from the Windows SDK), but this has never been built or run there.

## Sound

You hear work where it happens: picks on ice, soil and ore in time with the crew's swings, hammers, power tools
and welding at building sites, loads being tipped out, motors, and the hum of a working base. Things far from
the camera are quieter, and come from the side where you see them. The wind rises when a storm is on its way, a
siren warns of it, and the storm itself roars and rumbles until it has passed. While you land, the engine roars as hard as it burns. A meteor whistles down and strikes with a blow. News has its own short sounds.
The story from Earth has music: one piece for each of its five scenes, from a lonely piano over the dead city to horns, choir and
drums at the rocket. It keeps time with the pictures, waits with the pause and fades when you skip. The speaker button and M set its loudness too.
Every sound is computed by `tools/make_sounds.py` and the music by `tools/make_music.py`, which need only Python; nothing is recorded or downloaded.

## Controls

| Input | Action |
|---|---|
| Click, or drag a box | Select rovers (Shift adds) |
| Double-click / Ctrl+A or Cmd+A | Select all on screen / all |
| Right-click | Drive there; on a deposit: gather; on a building site: help build; on a damaged building: repair it; on the lander or a storage with a load on board: unload |
| Small round **i**, or a supply in the bar | Information card: what it is, what it does, what it costs. Esc closes it |
| M, or the speaker in the bar | Sound: full, low, off |
| T, the star in the bar, or a research lab | Ages and research |
| V, or the plants above the buildings | Moss, bushes, trees, none: then click a square or drag over an area |
| L, or the road button above the buildings | In a city: lay roads. Click a square, or drag from here to there. The button beside it takes them up |
| Row of buildings, or B then 1-9, 0, -, =, \, ] | Choose a building, then click to place it (Shift+click: several) |
| The arrow beside the buildings, or Build | Fold the row away, or open it. B opens it for one choice |
| Mouse on a picture / right-click on it | Name, price and purpose / its information card |
| N, or the corner of the small map | Small map: small, large, folded away |
| R / right-click or Esc | While placing: turn it / cancel |
| Click or drag on the small map / right-click on it | Look there / send the selected rovers there |
| Click a building or deposit | Show how it is doing, or how much is left |
| Delete | Take down the selected building (half the cost back; all of it if work has not begun) |
| I, or click the idle counter | Select idle rovers and drones |
| W A S D, arrows, or screen edge | Move the camera |
| Scroll, or + and - | Zoom |
| Q and E, or drag with the middle button | Turn the camera |
| Ctrl, Cmd or Option + number | Save the selection as a group |
| Number (twice) | Select a group (and go to it) |
| F10 (fn+F10 on most Mac laptops), the three bars at the top right, or Esc with nothing selected | Menu |
| F5 | Quick save |
| Space or W, A and D | On the way to Mars: engines, turn or lean |
| Space / X / Esc | Center on selection / stop / clear selection |
| F / P / H | Full screen / speed display / this list |

macOS may reserve Ctrl+number for switching desktops; Option+number does the same job.

## How it is organised

- `src/sim` - the game rules. Whole numbers only, 20 steps a second, no window or graphics.
  Everything that happens is a command, so the same seed and commands give the same game.
- `src/client` - camera, picking, selection, drawn ground, saved files. Testable without a window.
- `src/net` - shared matches: the host collects orders into turns, 10 a second, and everybody plays the same turns.
- `src/app` - window, input, drawing (SDL3 GPU), the playtest and the speed test.
- `data/*.ini` - rover, map, building, gathering, needs, weather, climate, water, age, research and match numbers; edit and restart, no rebuild needed.
- `shaders` - one HLSL set for Metal and Direct3D 12.
- `assets/sounds` - 16-bit mono WAV at 32 kHz. Replace a file to change a sound.
- `assets/music` - 16-bit stereo WAV at 32 kHz, one file for each scene of the story (8.5 seconds, then it rings on).
- `tools` - Blender scripts that made the models, the icon and the font image, the script that made the sounds, and those that make the Mac app.
- `packaging` - icon, install window and instructions for the Mac app.

## Tests

```bash
ctest --test-dir build -j 4
```

259 tests, two to five minutes on mains power (macOS can slow them several times over on battery): the launch (30 flights by the computer, 400 by imitation players) and the trip, the landing (flown by the computer on 20 maps, and by 400 clumsy imitation players), rules and repeatability, 500 rovers through a gap, 500 rovers across
30 random maps, crews, gathering, placing, building, power, batteries, neighbours and noise, supply ships with offers and forecasts, settler ships, both sides of every choice, the regions with an opening of their own each, needs, weather, meteors and repairs, ages, research, drones,
camera and selection, a graphics check, sound files and mixing, fog, key sites, every way to win and to lose, fair landings on
16 maps, whole matches between computer colonies at each difficulty, the air, planting, plants that spread, wild grass, dust and rain, lakes and rivers on 60 maps and in whole matches (nobody may drown or be cut off), pumps, fords, marinas and boats (which may not sail over land), airports, flights and cargo (planes may not fly through the ground), what a city needs, playing on after a win, saving and going on
exactly alike, damaged files, shared matches with delays, slow computers, people leaving and nonsense from strangers, a whole opening of 29 minutes on three maps played by commands
(nobody may be lost), and a playtest that plays by itself with simulated clicks and keys (from landing
to a small colony with research, then a night and a storm, then meteors, a repair, the reactor, the goals, the chapters and all ages, planting and the first rain, lakes, a pump and a ford, then matches with a win, a defeat and a lost colony, then every menu, saving,
loading and deleting, placing beside neighbours and the practice mode, the supply ship, the settler ship, the two ways of each age, the regions, then the way from Earth: the story, a lost rocket, the launch, the trip and every way to skip; the landing: crashed, tried again, flown cleanly and skipped; then a launch site and its ship, step by step; then a match shared by two games, with one ship for both) and saves pictures in `build/playtest`.

A crowd passes if every rover stops and at least 98% are within 25 m of their own place.
Late arrivals often stop at the edge of the group instead of driving right in: about one in eight
stops more than 10 m from its own place, and the worst seen across 30 maps was 66 m.

`build/red_frontier --bench` measures speed. Run it with nothing else busy.

### Matches played by the computer alone

Every colony run by the computer. Minutes until somebody won, one match each:

| Rivals, level | Maps | Minutes |
|---|---|---|
| 2, Easy | 6 | 83 |
| 2, Normal | 1, 2, 3, 5, 9 | 62, 60, 52, 60, 62 |
| 3, Normal | 4, 7 | 70, 58 |
| 2, Hard | 1 | 54 |
| 3, Hard | 8 | 56 |

Eight were won by air, two by people. Nobody died in any of them. Moss could be planted after 26 to 28 minutes, the first rain fell after
38 to 53, and 2 to 5 showers came before the end.

### Speed

Version 0.9.0 against version 0.8.0, measured in turn on an M2 Max at 2880x1800 with 500 rovers on a half-green Mars, seen from 340 m: the same within 2%
(192 to 198 frames/s). Only the story from Earth is slower: 10.7 ms a frame at 3456x2234, about twice as long as before.

Version 0.8.0 against version 0.7.0, measured in turn on an M2 Max at 2880x1800 with 500 rovers on a green Mars: the same within 2%
(80 to 172 frames/s from near to far). The launch from a full-size city takes 5.3 ms a frame on average, 6.9 ms for the slowest 1%.

Version 0.7.0 against version 0.6.0, measured in turn on an M2 Max at 2880x1800: the more detailed models make a frame take 9 to 35% longer.
500 driving rovers run at 88 to 225 frames/s from near to far, a base of 14 buildings with crews at 144 to 203, and 500 trucks in a forest at 81 to 175.

Version 0.5.0 against version 0.4.0, measured in turn on an M2 Max: 500 driving rovers at 2880x1800 the same within 2% (93 to 246 frames/s from near
to far); a base of 14 buildings with 500 rovers at work 0 to 15% slower a frame; a match of 3 colonies after 55 minutes, with plants, grass and lakes,
3 to 13% slower (134 to 176 frames/s). A made-up Mars that is green all over, in heavy rain, takes 6.5 ms a frame from 340 m against 5.1 ms for a
red one (`--green 1000 --rain 1`). A rising lake costs one step of about 12 ms, 22 ms at worst. Finding the places for the water takes about 0.13 s when a map starts.


From Earth to Mars, 3456x2234, a frame on average / slowest 1%: story 10.7 / 20 ms, launch 7.9 / 15.6 ms, trip 3.1 / 12.0 ms,
landing 5.5 / 7.0 ms (`--bench --story`, `--launch`, `--trip`, `--landing`). In a 2880x1800 window launch and trip held 120 frames/s.

Version 0.2.0, measured in turn with the version before: a match of 3 colonies after 40 minutes, 3456x2234, 7.3 to 9.4 ms
a frame (106 to 137 frames/s) against 6.6 to 10.5 ms; the slowest 1% 12 to 27 ms against 11 to 19 ms. 1000 driving rovers in a
2880x1800 window: 104 frames/s against 108.

Step 5 runs as fast as the version before it: 500 driving rovers in a 2880x1800 window, taken in turn on battery
power, 113 to 115 frames/s for both. Two copies sharing a match on one Mac each held 120 frames/s.
A saved game is 1.5 to 19 KB. Another map is ready in about 0.1 s.

Step 4, a match of 4 colonies after 40 minutes (63 rovers, 109 buildings), 3456x2234 at full 3D resolution:

| View | Average | Slowest 1% |
|---|---|---|
| Close (25 m) | 9.07 ms (110 frames/s) | 14.43 ms |
| Normal (90 m) | 7.33 ms (136 frames/s) | 12.56 ms |
| Far (160 m) | 7.82 ms (128 frames/s) | 14.02 ms |
| Whole area (340 m) | 7.44 ms (134 frames/s) | 14.62 ms |

Outside a match, measured in turn with step 3, 500 driving rovers run at the same speed as before (14.2, 10.1,
7.9 and 5.2 ms from near to far, within 0.1 ms of step 3).
A step of the rules takes 0.1 to 0.2 ms on average. The slowest in whole matches, when a building goes up, was mostly
25 to 60 ms, twice more (67 and 102 ms), with six matches running side by side; that can show as a short hitch.

The tables below are from step 3.


500 driving rovers, 3456x2234, on an M2 Max (38 graphics cores). A macOS service was using almost two
processor cores during these runs, so the slowest frames are worse than they need be. Step 2 was
measured in turn with step 3 for a fair comparison; each figure is the better of two runs:

| View | Step 2, average | Step 3, average | Step 3, slowest 1% |
|---|---|---|---|
| Close (25 m) | 14.41 ms | 14.21 ms (70 frames/s) | 17.61 ms |
| Normal (90 m) | 10.08 ms | 10.89 ms (92 frames/s) | 23.60 ms |
| Crowd (160 m) | 7.98 ms | 8.28 ms (121 frames/s) | 12.53 ms |
| Whole area (340 m) | 5.19 ms | 5.35 ms (187 frames/s) | 11.61 ms |

Other scenes, worst view of each (average / slowest 1%): the crowd driving through a base of
40 buildings at night with all lamps and headlights 7.39 / 12.53 ms, and in a storm 8.58 / 16.06 ms; 500 rovers gathering with up to
136 people outside 9.18 / 14.23 ms by day and 9.12 / 12.82 ms at night (`--bench --base 14 --crews`).
Placing a building while 500 rovers drive takes one step of up to 18 ms, and the placing preview adds
0.4 ms a frame (14 ms at worst).

The game lowers the resolution of the 3D picture by itself (to 50% at the least) when it cannot
hold 60 frames/s; text and panels stay sharp. The target machine, an M1, has not been tested.

For slower computers, Settings has "Graphics: Low, faster" (`--low` for speed tests and pictures). It draws the 3D picture at
70% resolution at most, smooths edges 2 times instead of 4, leaves out the soft shade where things meet, and changes to simpler
models sooner. The rules of the game stay the same. The heaviest scene, 500 trucks in a forest (`--bench --units 500 --green 1000`),
3456x2234 on the M2 Max, average time for a frame:

| View | High | Low |
| --- | --- | --- |
| Close (25 m) | 16.54 ms (60 frames/s) | 7.72 ms (130 frames/s) |
| Normal (90 m) | 12.39 ms (81 frames/s) | 6.20 ms (161 frames/s) |
| Crowd (160 m) | 10.68 ms (94 frames/s) | 5.20 ms (192 frames/s) |
| Whole area (340 m) | 7.24 ms (138 frames/s) | 4.21 ms (238 frames/s) |

## Known limits

- The launch is a game, not a simulation: real rockets take about nine minutes to orbit, and nothing here is to scale in time.
- The sounds of launch and trip are those of the landing and the colony; there is no music and no voice.
- The landing is flown in one plane, left and right only, and the ship passes through boulders.
- The computer players rarely win by key sites; you can.
- A building that has stopped at a limit (too little ice, or full stores) waits for 5 units more, or 5% room, before it goes on.
  Before, it switched up to 16 times a second and the numbers flickered.
- Saved games of version 0.5.0 can be loaded, those of 0.4.0 and earlier cannot. Games saved in 0.6.0 or 0.7.0 do not open in 0.5.0; those two open each other's. Games saved in 0.8.0 do not open in any older version, and it opens those of 0.5.0 to 0.7.0. Games saved in 0.9.0 do not open in 0.8.0 or older, and it opens those of 0.5.0 to 0.8.0. Both sides of a shared match need the same version.
- Damaged buildings wait for you to send rovers; only rovers that have just finished a building nearby go on to them by
  themselves. The computer players send theirs.
- The computer players may build a nuclear reactor, but in six matches looked at none ever did.
- Plants cannot be taken away again except by building on them, and nobody can harm those of others.
- The computer players plant mostly moss.
- Craters are gone after loading a saved game.
- Vehicles never get hurt by a meteor, and people indoors are safe.
- A computer colony that lands far from ice can stay small.
- Difficulty is not a promise on every map: a crowded map can hold a Hard rival back.
- In a narrow window the scores hide while the controls list is open, and the small map moves to the left.

- Gaps narrower than about 8 m count as closed, because crowds wedge there. Nothing on screen
  shows this yet; rovers sent into one stop at the nearest place they can reach.
- Two rovers at work that have blocked each other for 20 seconds in a narrow lane drive through each other.
- Boats are decoration: the food comes in evenly, whatever each boat is doing. They cannot be chosen or sent anywhere, and now and then two pass
  through each other. Trucks may drive through the part of a jetty that stands on land.
- Lakes and rivers never fall again, and routes do not avoid fords although they are slower.
- Beyond the edge of the map rivers run straight on, without trees beside them.
- River beds cut into the drawn ground only, so banks can look jagged at cliffs, and lakes have a hard red rim. Pines and birches show dark
  balls from very near, and rain at night is hard to see.
- Tufts of grass are drawn up to about 150 m away; beyond that only the ground is green.
- Crowds park loosely (see Tests).
- One deposit gets crowded: 3 rovers bring about 25 a minute each, 20 bring 20 each, 100 only 8 each.
- Crews belong to their rover. The people counted in the bar live and work indoors and are not drawn.
- Crews walk in a straight line: with many rovers at one deposit they can walk through each other or a rover.
- In small windows the ages panel covers part of the messages at the top left, and a research card covers part of that panel.
- Names and addresses take plain Latin letters only.
- In a small window "Large" can make the interface only a little larger, because the panels must still fit.
- When the stores are full, loaded rovers wait beside them.
- Drones pass through each other, and through thin antennas, when many share one place.
- Computer colonies lay no roads, and trucks drive where they like, not along them.
- Residents in the streets are decoration too: up to three from each home, never more than live in the colony. They step aside for rovers. At night and in rain fewer go out, in storms none.
- The airlocks on the dome are decoration. Pipes lay themselves, are drawn straight and rovers drive over them.
- In small windows the text in the build menu gets small.

## Not tested

- Updating on any other Mac, from GitHub itself, or from an app Apple has checked. On this Mac a signed copy replaced itself
  with a newer one from a local page; a changed image and a changed page were refused, and saved games stayed as they were.

- The launch from Mars flown by a person. It has the same path, wind and time as the launch from Earth.
- Whether story, launch and trip are fun, and how hard the launch is for a person. The first version was too easy
  for a person, so the path is now less than half as wide and the wind three times as strong. Imitation players lost 2 of 400
  flights; letting go of the keys loses the rocket after 8 seconds.
- Earth and space on Windows: the new shader has only run on a Mac.
- Whether the landing is fun, and how hard it is for a person. Imitation players with slow reactions landed 200 times out of 200
  when careful (a third cleanly) and crashed 85 times out of 200 when hasty.
- The Mac app on any other Mac, or on a macOS older than 27.2 (it is built for 13 and newer, and the compiler checks that).
- Starting the signed app on somebody else's Mac. Versions 0.2.0 to 0.8.0 are signed and passed Apple's check, and macOS accepts
  a copy marked as downloaded on the Mac that made it.
- An installed 0.8.0 replacing itself with 0.9.0.
- Updating an installed copy on more than one Mac. From 0.4.0 to 0.5.0, 0.6.0 to 0.7.0 and 0.7.0 to 0.8.0 it worked on one.
- Whether the choice of an order is a real one for a person, whether the prices are right, and whether stopping at dawn is welcome or a nuisance.
  The numbers were only tried with computers playing. Survey and storm crews were not compared with the other offers.
- Whether the two ways of each age feel like real choices to a person, and whether both are fun. Only computers have played whole games with them.
- Whether placing beside neighbours is fun for a person without any reward, and how its tick sounds. That is what the practice mode is for.
- Automatic resolution and the low graphics on a machine slow enough to need them. The switching itself is tested.
- The playtest with clicks builds its colony under a calm afternoon sky; it sees night and a storm on a
  ready-made base with a shortened day. The real day and storms were played by commands only.
- A meteor during a live shared match (repeatability and saving across a strike are tested), and that one on unseen ground stays hidden.
- Whether filling the ship is fun, and how long it takes a person. The time was only measured with computers playing.
- Whether planting is fun, and whether green ground, rain and thunderstorms come at the right time for a person: the numbers
  in `data/climate.ini` were set with matches between computer colonies. The same goes for grass, lakes, pumps and the worth of drones.
- How long the battery lasts now. The game holds 60 frames/s on battery power and 15 while another window is in front; neither the
  real running time nor the limit for the window behind has been measured.
- How often meteors should fall, and whether the goals are clear to somebody who has never played: only a person can tell.
- How the balance feels to a person, above all whether Easy is easy enough.
- Windows (the new shaders have not been compiled for Direct3D 12 either), any M1 or Intel Mac, and any other graphics chip.
- A shared match between two real computers, over Wi-Fi or the internet. It was tested with two copies on one Mac and with
  made-up delays. Finding games was tested on one Mac only. Four people were
  tested inside one program.
- That two different kinds of processor compute exactly the same game (multiplayer needs this). If they ever differ,
  the match notices and everybody plays on alone.
- The thread that feeds the loudspeaker has had no thread check of its own.
- Memory and thread checks (AddressSanitizer, ThreadSanitizer) found nothing in the rules or in one playtest,
  but have not run over a whole long match.
- Input by hand with a real mouse or trackpad; the playtest feeds in simulated input.

- Whether a marina or an airport is worth its price to a person: the numbers were only tried with computer colonies.
- How long a game takes a person. Played by the computer alone on 32 maps (normal), the ship was ready after 128 minutes on average
  (108 to 180). The City age took 30 of them and the Space age 27.

## Sources and licences

Red Frontier is under the [MIT licence](LICENSE): use, change and share it, also in paid games, as long as the copyright
notice stays with it. That covers everything made for this game: code, models, sounds and pictures. The libraries in
`third_party/`, the ground textures and the font come from others and keep their own licences:

| What | Source | Licence |
|---|---|---|
| SDL 3.4.22 | https://github.com/libsdl-org/SDL | zlib |
| GLM 1.0.3 | https://github.com/g-truc/glm | MIT |
| cgltf, commit 85cd623 | https://github.com/jkuhlmann/cgltf | MIT |
| stb_image, stb_image_write, commit 2186693 | https://github.com/nothings/stb | MIT or public domain |
| ENet 1.3.18 | https://github.com/lsalzman/enet | MIT |
| Sparkle 2.11.1 (only in the Mac app) | https://github.com/sparkle-project/Sparkle | MIT, parts BSD and zlib |
| Ground and rock textures: `gravelly_sand`, `sandy_gravel_02`, `red_laterite_soil_stones`, `cliff_side` | https://polyhaven.com/textures | CC0 |
| Building textures: `blue_metal_plate`, `box_profile_metal_sheet`, `concrete_wall_008`, `red_brick`, `white_stucco`, `roof_slates_03`, `concrete_pavement` | https://polyhaven.com/textures | CC0 |
| Interface font image, made from Inter | https://rsms.me/inter, copy shipped with Blender | SIL Open Font License 1.1, text in `assets/ui/OFL-1.1.txt`. Copyright The Inter Project Authors |
| Menu pictures of the buildings, piles and the drone | Taken of the game's own models by the game: `red_frontier --icons assets/ui/icons.png`. Run it last: several of the scripts below still write their old pictures into that file | - |
| App icon and install window | Made for this game (text in Inter), `tools/make_icon.py`, `tools/make_dmg_background.swift` | - |
| All sounds | Made for this game, `tools/make_sounds.py` | - |
| Music of the story | Composed for this game, `tools/make_music.py` | - |
| Rock models | Made for this game, `tools/make_models.py` | - |
| Rovers, dump trucks, space suits and people in everyday clothes | Made for this game, `tools/make_living.py` (reuses the parts of `make_port.py`) | - |
| City ruins, cars, bus, oil pump, stranded ship, dead tree | Made for this game, `tools/make_earth.py` | - |
| Rocket and launch tower on Earth, the ship to Mars, engines and wings of the ship to Titan | Made for this game, `tools/make_rocket.py` (reuses the parts of the other tools) | - |
| Earth, Mars, sky, clouds and stars | Calculated while playing, `shaders/earth.frag.hlsl`; the ground close by also uses the ground pictures listed here | - |
| Drone and drone pad, first versions | Made for this game, `tools/make_drone.py` (after `make_buildings.py`) | - |
| Water pump | Made for this game, `tools/make_pump.py` (after `make_buildings.py`) | - |
| Town hall, farm, factory and the other city buildings, street lamps, first versions | Made for this game, `tools/make_modern.py` (after `make_city.py`) | - |
| School, clinic and orchard | Made for this game, `tools/make_civic.py` (reuses the parts of `make_town.py`) | - |
| Marina, jetty and fishing boat, first versions | Made for this game, `tools/make_marina.py` (after `make_modern.py`) | - |
| Habitat dome, storage and town houses with real-looking surfaces | Made for this game, `tools/make_real.py` (takes the place of the older models with the same names) | - |
| All other buildings of the Mars base with real-looking surfaces | Made for this game, `tools/make_base.py` (reuses the parts of `make_real.py`) | - |
| Launch site, rocket, crane, its hook, arms and supply truck | Made for this game, `tools/make_launch.py` (reuses the parts of the other tools) | - |
| City buildings, homes and street lamps with real-looking surfaces | Made for this game, `tools/make_town.py` (reuses the parts of `make_base.py`) | - |
| Marina, jetty, fishing boats, airport and planes with real-looking surfaces | Made for this game, `tools/make_port.py` (reuses the parts of `make_town.py`) | - |
| Ice, regolith and ore, the pieces people carry, and the cargo drone with its grab, with real-looking surfaces | Made for this game, `tools/make_outdoors.py` (reuses the parts of `make_living.py`) | - |
| Airport and planes, first versions | Made for this game, `tools/make_airport.py` (after `make_marina.py`) | - |
| Houses, first versions | Made for this game, `tools/make_city.py` (after `make_buildings.py`) | - |
| Moss, bushes and trees outdoors | Made for this game, `tools/make_plants.py` | - |
| Lander, buildings, meteor, lamps, mast, plants, deposits, carried rocks, pipes, key-site mast, and the flat symbols of the menus | Made for this game, `tools/make_buildings.py` | - |
