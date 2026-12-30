# The game loop of Red Frontier

A design, based on version 0.8.0. Steps 1 (neighbours, feedback while placing, practice mode), 2 (supply ships, forecasts, offers), 3 (two ways in each age) and 4 (settler ships, a shorter City and Space age) are built; the rest is not. "Now" means what the game does today, "New" what is proposed.

## Where the loop stands today

Measured in six games the computer played alone to the launch (maps 1 to 6, normal). A person plays differently, so read the
times as a guide.

| Chapter | Minutes | Buildings placed | What mostly held it up |
|---|---|---|---|
| Landing | 3 | 3 | supplies |
| Outpost | 17–21 | 14–20 | research |
| Colony | 11–14 | 6–14 | supplies and people |
| Terraforming | 27–50 | 47–70 | **waiting for the air**: 46–88% of the time |
| City | 60–92 | 62–139 | **waiting for 200 people**: 75–98% of the time |
| Space | 28–49 | 26–54 | filling the ship |

A whole game takes 174 to 206 minutes. What that and the rules show:

1. **The first 40 minutes have a loop. The last two hours are a treadmill:** more homes, more people, more farms, more homes.
2. **Placing is the verb you repeat, 165 to 264 times a game, but where you place hardly matters.** Pipes reach 50 m, and only
   ice, water and level ground ask for a particular place.
3. **Research is a list, not a choice.** All 15 studies are plain percentages. The computer had finished 14 or 15 every time.
4. **Food is a dead resource.** From Terraforming on its stores are full 78–99% of the time.
5. **Nothing runs out.** A whole game digs up 14–26% of the ice, 26–31% of the regolith and 6–9% of the metals.
6. **Danger shrinks while you grow.** Better air makes dust storms rarer and weaker. Five of the six games lost nobody, one lost three people.
7. **Key sites have almost no use when you play alone.** Holding them is a milestone that leads nowhere.
8. **Nothing carries over to the next game.** There is no reason to start a second one but another map.

The design repairs these with **four connected systems**, not with more buildings.

---

## 1. Core loop

> **Place** a building where it fits its neighbours → it works better and settlers come → spend what it makes on the next
> building, an order from Earth or a lasting choice → the settlement can do new things, and the next window tests it in a new way.

**Primary verb: place.** Sending crews to dig is the second verb. It starts things, but one click runs for minutes.

**New: neighbours.** Placing should feel like fitting a piece into a puzzle. Four rules, no more:

| Building | Likes beside it (within 12 m) | Gains |
|---|---|---|
| Greenhouse / farm | Ice extractor or water pump | 25% more food and oxygen |
| Refinery / factory | Storage | 25% more metals |
| Homes | Greenhouse, orchard, school or clinic | Room for 25% more people |
| Homes | **Not** a refinery, reactor, garage or airport | One of these cancels the gain |

The rules pull against each other. Farms want the ice, homes want the farms, refineries want the storage, the storage wants to
be near the deposits, and homes want to be away from the refinery. That tension is the puzzle, and every map lays it out differently.

It does not solve itself. In four games the computer, which ignores neighbours, had 0 or 1 of its 9 to 15 greenhouses beside ice
or water after two hours, and 0 to 3 of its 12 to 19 refineries beside a storage.

**The five-minute test.** A practice mode with free, instant buildings, no goals and no rewards. If you don't go on placing for five
minutes because it feels good to make things fit, we change the rules before building anything else.

## 2. Session loop: one window, 16 minutes

**New: the supply ship.** From the Outpost age on a ship from Earth comes every second dawn. The time from one ship to the next is
a **window**. One window is a short session, two are a long one.

| | What happens |
|---|---|
| **Start** (dawn) | The ship unloads what you ordered last time. A card shows the **forecast** for this window and the **offers** for the next ship. |
| **Goal** | Be ready for the forecast, afford one order, and finish the next goal of the chapter. |
| **Middle** | Dig, place, study. The forecast arrives around the second day. |
| **End** (dawn) | A short report: what came, what was lost, what grew. The game saves, and offers **Next window** or **Save and stop**. |

The report never stops a shared game. It shows as a card at the side there.

## 3. Meta loop: expeditions

**New.** After your ship has left, or from the menu, you can lead another landing of 2091 in another part of Mars. Kept between games:

- **Regions**, each with its own problem. Each ship you launch opens one:
  - *Dust Belt*: storms come twice as often, regolith piles are twice as rich. Solar power alone fails.
  - *Ice Cap*: ice everywhere, short days, few metals. You live off refineries, batteries and trade.
  - *Crater Field*: many meteors, but each leaves a small pile of metals. You build spread out, and race for what falls.
- **Founders**: who your four people are. Milestones open them, so even a game you never finish leaves something:
  - *The first four*: as now.
  - *Pilots* (reach the Colony age): they land with two drones and can build a drone pad at once.
  - *Gardeners* (make the air breathable): plants grow outdoors at half the usual air.
  - *Traders* (take eight orders in one game): every ship brings one offer more.
- **A logbook**: every ship launched, with its region, founders, date and time.

There are no permanent bonuses such as "+5% metals". The next game is different, not easier. Region × founders gives 16 openings.

## 4. Economy

Shares are of everything spent over the six games.

| Resource | Kind | Sources | Uses now | New |
|---|---|---|---|---|
| Regolith | soft | rovers, drones, cargo planes | refineries 51%, buildings 36%, ages 5%, ship 4%, research 3%, vehicles 2% | price of some orders |
| Ice | soft, needed to live | rovers, extractors, pumps, cargo planes | greenhouses and air plants 46%, drinking 38%, ship 10%, the rest 7% | farms by the water need fewer rovers |
| Metals | scarcer | rovers, refineries, cargo planes | buildings 57%, ship 20%, ages 11%, research 8%, vehicles 5% | price of some orders |
| Food | **dead** from Terraforming on | farms, orchards, boats | eating, and 1,000 for the ship | **what Earth pays for**, and bad harvests |
| Oxygen | early limit | greenhouses, plants, air plants | breathing; free at 100% air | none: it retires on purpose |
| Power | a rate | sun, reactors, batteries | everything that runs | cold spells |
| People | **scarcest** | arrivals | crews | orders and big ships bring groups |
| Orders | **scarcest choice** | one each window | – | one of 2 to 6 offers |

Roads and grass are looks only, and stay that way: not everything has to be a system.

**How you reinvest:** regolith and metals buy *more*, orders buy *something you cannot make*, choices buy *another way to play*.

**Food gets its use through the story:** Earth is crowded and hungry. First Earth feeds Mars, later Mars feeds Earth.

## 5. Progression

**Vertical (stronger):** more buildings and rovers, better places, and the plain studies.

**Horizontal (different):** **New: four forks**, one for each age. You take one side and the other closes for this game.

| Age | One way | Or the other |
|---|---|---|
| Outpost | **Field camps**: storages can stand anywhere you have explored, without pipes | **Flying crews**: drones can also build and repair |
| Colony | **Open pits**: extractors also work on regolith and metals | **Trade charter**: two orders from every ship |
| Terraforming | **Wild planting**: plant anywhere you have explored | **Overdrive**: a switch on air plants: twice the air for twice the power and ice |
| City | **Tall town**: homes hold 50% more, but neighbours no longer help them | **Garden town**: homes beside trees or water hold 50% more |

Every side is a new action or a new place to build. Three City studies that only repeat earlier ones (Farm machines, Big tippers,
Highways) are no longer offered. Whoever has them keeps them.

| | Early (Landing, Outpost) | Middle (Colony, Terraforming) | Late (City, Space) |
|---|---|---|---|
| Question | What do we lack? | What do we specialise in? | What do we give away? |
| You think about | the next building | the forecast, forks, where districts go | which good to turn into people and ship parts |
| Scarce | time and metals | power and crew | room in good places, orders |

## 6. Escalation

**New: the forecast.** Each window brings one thing, announced at dawn. It changes *what kind* of problem you have, not how big the numbers are:

| Forecast | From | Tests | Who prepared gains |
|---|---|---|---|
| Quiet | Outpost | nothing | time to grow |
| Dust season | Outpost | solar power, trips | work goes on inside |
| Meteor shower | Colony | crowded building | with repairs ready, little is lost |
| Cold spell | Colony | batteries, power at night | people keep coming |
| Bad harvest: farms give half | City | a second kind of food | food sells for twice as much |
| Big ship: 20 settlers | City | free homes, school, clinic | up to 20 people at once |

- From Terraforming on, two can come together. A dust season in a cold spell is a new problem, not a bigger one.
- Neighbours add to it: a tight base earns more, but one meteor hits more of it.
- Dust seasons still fade as the air thickens, as the story promises. Bad harvests and big ships take their place.
- An unprepared window costs time and chances. It does not end the game.

**Big ships replace the long wait in the City.** The aim is 30 to 40 minutes there instead of 60 to 92.

## 7. Choices that matter

| How often | Choice | What it changes |
|---|---|---|
| Every building | Here, where it fits, or there, where there is room for later? | which places are left |
| Every window | **One order**: for the forecast, or for growth? | what you have in the next window |
| Every age | One side of the fork | actions for the rest of the game |
| Every game | Region and founders | the opening |

**The offers**, two at a time. The order arrives with the *next* ship, so you decide for a window you know little about:

| Offer | What it does |
|---|---|
| Settlers | 8 people, if there are homes for them |
| Reactor kit | one reactor to place, without its cost |
| Survey | shows the map within 300 m and marks the richest fields |
| Storm crews | for one window, dust does not slow work outside |
| Seedlings | 40 squares of plants to lay out, without cost |
| Guest scientists | for one window, the lab studies two things at once |

**Key sites get a use:** each relay mast you hold adds one offer to every ship. Exploring and sending rovers there pays off when you play alone, too.

## 8. Feedback for placing

Before you click:
- The outline snaps, and answers in the same frame.
- Lines run to every neighbour that counts, green for a gain, red for noise. The result stands beside it: "Food +25%".
- Good places nearby glow faintly while you hold a building.
- A soft tick for each neighbour gained, a tone higher for each further one.

When you click:
- The outline drops into the ground at once, with dust and a thud. In a shared game too, before the order comes back.
- Pipes run out to the neighbours.

When it is finished:
- Lights come on, and a short glow runs along the lines to each neighbour that now works better.
- The gain stands on the card of the building, with its reason.

Limits: nothing covers the ground you are aiming at. All of it follows the volume setting. No shaking of the picture.

## 9. Why start a second session

1. **Something is on its way:** "Your reactor lands at dawn."
2. **A known test ahead:** the forecast for the next window is on the card when you stop.
3. **A fork left open:** the next age, and which side to take.
4. **A door just opened:** a founder or region that is new since last time.
5. **"Continue" says it:** "Window 5 · reactor on board · cold spell ahead".

No daily rewards, no streaks, nothing that runs out while you are away.

---

## Warnings: treadmills and dead resources

| Risk | Where | Answer |
|---|---|---|
| **Treadmill** | City: homes → people → farms → homes | big ships, the City fork, less time |
| **Treadmill** | Space: 28–49 minutes of filling | every window can speed one part up; if it still drags in the test, cut the amounts |
| **Waiting** | Terraforming: the air | wild planting or overdrive: both let you act on it |
| **Dead resource** | Food | Earth buys it, bad harvests |
| **Dead content** | Key sites when alone | more offers |
| **Dead content** | Percent studies | forks beside them, three withdrawn |
| New risk | One neighbour pattern is always best | maps, noise, meteors and the City fork must break it up; measured in step 1 |
| New risk | One offer is always best | the computer plays each offer alone; none may win more than a third of the comparisons |
| New risk | Too much to read at dawn | one card, one forecast, two offers, one click |

**Left out on purpose:** fighting, a playable Titan, more buildings, trade between players, a currency that carries over.

---

## Building it

Each step can be played by itself. After each I stop, so that you can try it. Later steps depend on what you think of the earlier ones.

| Step | What | Done when |
|---|---|---|
| **1. Neighbours** | four rules, feedback, practice mode, computer players use them | you enjoy placing for five minutes without rewards; a well-placed base makes at least 15% more than a careless one with the same buildings |
| **2. Windows** | ship, forecast, offers, dawn report, food as payment, masts | every window has a decision; food stores full less than half the time in the City |
| **3. Forks** | four pairs, three studies withdrawn | computer games with either side finish within 15% of each other |
| **4. Pace** | big ships, City and Space shortened | a computer game takes 100 to 130 minutes; no more than 6 minutes without something new to decide |
| **5. Expeditions** | regions, founders, logbook | each region needs another opening: the plan for the usual one does clearly worse there |

Every step: rule tests, the automatic playtest, pictures looked at, speed measured with 500 units, old saves loaded.

**What step 2 does differently from this plan**, to keep it simple or because the measurements asked for it:

- The first ship is announced when the Outpost age begins, and the first window is always quiet.
- From the City age on the ship takes **two** orders, and prices rise with each age (from 1 to 14 times). With one order and flat prices, food stores were still full 61–95% of the time there.
- Guest scientists make the lab twice as fast; two studies at once would have needed a second place in every list.
- Storm crews stay until they have worked through one dust season, so an order in a quiet window is not wasted.
- Big ships come with step 4.

**What step 3 does differently from this plan:**

- The trade charter is one more order **and one more offer**: an order more is no choice when only two things are on offer.
- Open pits dig half as fast as an extractor on ice, so that rovers stay worth having.
- Wild planting also doubles the air that plants can make. Without that, planting further out had no effect once the limit was reached.
- Garden homes count trees or water even where it is too loud for other neighbours.
- A city that already had Tall houses becomes a tall town: its homes no longer gain from their neighbours.

Measured with the computer playing alone, minutes until its ship leaves for Titan, with the other pairs chosen freely:

| Pair | Maps | One way | Other way | Difference |
|---|---|---|---|---|
| Field camps, Flying crews | 16 | 163 | 180 | 10% |
| Open pits, Trade charter | 32 | 164 | 184 | 12% |
| Wild planting, Overdrive | 16 | 174 | 163 | 7% |
| Tall town, Garden town | 16 | 167 | 171 | 2% |

A game was stopped after 300 minutes and then counts as 300. The time varies more from map to map (133 to 300 minutes) than between the two ways.

**What step 4 does differently from this plan:**

- Big ships are called **settler ships** and come with every second window by themselves, not as a forecast that may or may not turn up. They bring up to **60** people, not 20: with fewer the City stayed long.
- The City chapter ends with **150** people instead of 200 (in a team 120 for each settlement instead of 150).
- The Space age costs 800 of each supply (was 1,000), the launch site 700 regolith and 700 metals (was 1,200 each) and two minutes (was three). The ship takes 3,000 metals, 1,200 regolith, 3,500 ice and 700 food (was 5,000, 2,000, 6,000 and 1,000).
- Refineries leave more regolith when metals are plentiful. Before, they used up the regolith that homes need.
- Computer players save up for the launch site instead of building homes without end, and lead pipes to level ground when none is near.

Measured with the computer playing alone, minutes until its ship is ready:

| | Maps | Before | After |
|---|---|---|---|
| Whole game, normal | 32 (before: 16) | about 166 | 128 (108 to 180; 20 of 32 within 130) |
| City age | | 58 | 30 |
| Space age | | 43 | 27 |
| Whole game, easy | 8 | 222 | 169 |
| Whole game, hard | 8 | 128, and one never finished | 100 |

The four pairs of step 3 are still even: 125 and 131, 123 and 131, 130 and 121, 126 and 126 minutes (16 maps each).

**Not reached:** "no more than 6 minutes without something new to decide". The longest wait in a game is 8 minutes on average (11.6 at worst), and there are three or four above 6 minutes. Most begin at a landing and last until the next day. Expeditions (step 5) could fill them.

### Built: step 5, part 1, the regions

Three regions beside the usual Mars, chosen on the start screen (by the host in a shared game). A first trial showed that numbers
such as "twice the regolith in the ground" change nothing: every opening is held up by how much rovers bring, not by what lies there.
So each region changes **what a rover brings at a time**, and has one rule that pays for it.

Measured with the computer playing alone on 12 maps, in minutes. "Usual" plays as on the Open plains and leaves the region's rule unused:

| | To the Colony age, own opening | Usual opening | Slower by | Whole game | People lost |
|---|---|---|---|---|---|
| Open plains | 24.7 | | | | |
| Dust Belt | 21.0 | 25.6 | 22% | 110 (98 to 135) | 0 |
| Ice Cap | 28.4 | 35.4 | 25% | 139 (127 to 158) | 0 |
| Crater Field | 22.3 | 39.3 | 76% | 127 (115 to 139) | 0 |

Easy games take 138, 164 and 161 minutes, hard ones 84, 116 and 96 (6 maps each, no deaths before the Colony age).

Different from the design:

- Regions open with a first city or a first launch in a region, not only with launches, and the player picks which.
- Reactors cost 60% in the Dust Belt, and ships take two orders at the Ice Cap from the start. Without that neither opening paid off.
- In the Crater Field nobody can do without the piles. There the rule is a must rather than a choice.

### Data files

```ini
# buildings.ini: more keys for buildings there already are
[greenhouse]
likes = extractor pump
likes_pct = 25
[dome]
likes = greenhouse orchard school clinic
likes_pct = 25
[refinery]
likes = storage
likes_pct = 25
loud = 1

# colony.ini
[build]
beside_m = 12

# windows.ini, new
[window]
days = 2
from_age = 1
offers = 2
[forecast.cold]
age = 2
heat_pct = 200
[offer.settlers]
people = 8
pay = food
price = 300

# tech.ini: new studies at the end, `closes` names the other side
[camps]
age = 1
closes = flyers
effect = camps

# regions.ini, founders.ini: which numbers of the other files they change
```

### Structures

```cpp
// The simulation: part of the saved game and of the comparison between computers
struct Window {                       // one for the whole planet
    u32 next = 0;                     // step at which the next ship lands
    u8 number = 0;
    std::array<u8, 2> forecast{};     // what this window brings
    u64 rng = 0;                      // its own numbers, so that maps and weather stay as they are
};
struct Colony {                       // in addition
    std::array<u8, 6> offers{};       // for the next ship
    std::array<u8, 2> ordered{};      // two with the trade charter
    std::array<u8, 2> kits{};         // buildings or plants to place without cost
    u32 boost = 0;                    // storm crews, scientists: active in this window
    u8 founders = 0;
};
// Worked out again when buildings change, never saved
struct Beside { i32 pct = 0; std::array<u32, 4> from{}; bool noisy = false; };
Beside Sim::beside(u8 player, u8 type, Vec2i p, i32 turn) const;   // also for the outline, before you click

struct TechType  { /* as now */ i32 closes = -1; bool withdrawn = false; };
struct SimConfig { /* as now */ u8 region = 0; std::array<u8, 4> founders{}; };
enum class CommandType : u8 { /* as now */ Order = 16 };           // building: which offer

// The app: profile.ini beside settings.ini, never part of a match
struct Profile { u32 regions = 1, founders = 1; std::vector<Launch> log; };
```

### Flow of a window

```text
dawn: deliver(ordered) → settle(forecast) → draw forecast and offers → report and save
  └ Order command: pay now, arrives at the next dawn
second day: the forecast happens, through the storms, meteors, heat and arrivals there already are
```

### What has to keep working

- **Saves:** format 12. Games from 0.5.0 on still load: they start with an empty window, and their first ship comes at the next second
  dawn. Studies are only added at the end, and `GameData::opens` learns the list of today.
- **Shared games:** network version 9, so all players need the new version. One forecast for all, but everybody orders for themselves.
  Regions are chosen by the host, founders by each player. The profile stays on each computer.
- **Same result on every computer:** whole numbers only, and every choice is a command.
- **Speed:** neighbours are worked out when a building appears or goes, not at every step.
- **Computer players** must use each system in the same step that brings it. Otherwise the tests say nothing about balance.
- **The story:** its goals stay. Windows run beside the chapters and need no new ones.
