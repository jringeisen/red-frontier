#include "client/story.h"
#include <algorithm>

namespace rf {
static const ChapterText kTexts[kChapters] = {
    {"Landing", "Can four people survive here?",
        "Four people have landed on Mars.", "Dig, make power and air, and get through the first night."},
    {"Outpost", "Can we live without Earth?",
        "The four have come through. Mars can be lived on.", "Now make what you need yourselves, and give the first settlers a home."},
    {"Colony", "Can others follow?",
        "The outpost stands on its own feet. Nothing has to come from Earth any more.", "Word gets home, and more people set out. Make room and work for them."},
    {"Terraforming", "Can Mars live?",
        "A real community lives here now, but only under glass and in suits.", "Thicken the air. Plants, rain and in the end a breath without a mask will follow."},
    {"City", "Is it a good life?",
        "Children play outside who have never worn a suit.", "Earth has nothing left to give. A city needs more than homes: schools, doctors and something good to eat."},
    {"Space age", "What do we give back?",
        "The city stands. From here the stars look close again.", "Four people came from Earth. Build a ship, and four of yours go on to Titan."}};
const ChapterText& chapterText(int c) { return kTexts[std::clamp(c, 0, kChapters - 1)]; }

int chapterOf(const Sim& s, u8 player) { return s.hasColony() ? std::min<int>(s.colony(player).age, kChapters - 1) : 0; }

int yearOf(const Sim& s) {
    constexpr i64 day = i64(480) * kTicksPerSecond;
    return kFirstYear + int(i64(s.tick()) / day) + (s.data().climate.on() ? s.air() / 10 : 0);
}

static std::string num(i64 v) { return std::to_string(v); }

i32 cityCrowd(const Sim& s) { return s.data().ages.size() > 5 ? s.crowdFor(s.data().ages[5]) : 200; }
std::vector<Goal> goalsOf(const Sim& s, u8 player, Told told) {
    std::vector<Goal> g;
    if (!s.hasColony()) return g;
    const Colony& c = s.colony(player);
    const GameData& d = s.data();
    const int chapter = chapterOf(s, player);
    const i64 crowd = cityCrowd(s);
    i64 room = 0;
    for (size_t p = 0; p < s.players(); p++) if (s.team() || p == player) room += std::max(s.colony(u8(p)).housing, s.colony(u8(p)).people); // homes are few for a moment while taller ones go up
    const std::string all = s.team() ? ", all of you together" : "";
    const auto count = [&](const char* id) { i64 n = 0; for (const Building& b : s.buildings()) n += b.owner == player && s.typeOf(b).id == id; return n; };
    // Also when it still has to be finished: there is something else to do meanwhile. Not on offer in these rules: left out
    const auto build = [&](const char* id, std::string text, std::string why, i64 want = 1) {
        for (const BuildingType& t : d.buildings) if (t.id == id && t.age <= c.age) { g.push_back({std::move(text), std::move(why), std::min(count(id), want), want, id}); return; }
    };
    const auto reach = [&](std::string text, std::string why, i64 have, i64 want, const char* building = "", bool wait = false) { if (want > 0) g.push_back({std::move(text), std::move(why), std::clamp<i64>(have, 0, want), want, building, wait}); };
    const auto squares = [&](u8 kind) { i64 n = 0; for (const Plant& p : s.plants()) n += p.kind == kind && p.owner == player; return n; };
    const AgeType* next = c.age + 1u < d.ages.size() ? &d.ages[c.age + 1u] : nullptr;
    const auto way = [&](int age) { // the fork of an age: any side will do
        for (size_t i = 0; i < d.techs.size(); i++) if (const TechType& t = d.techs[i]; t.closes > int(i) && t.age == age)
            g.push_back({"Choose " + t.name + " or " + d.techs[size_t(t.closes)].name + ": press T", "You can take only one way, and it shapes the rest of the game", c.has(i) || c.has(size_t(t.closes)), 1, "", c.tech >= 0, count("lab") > 0});
    };
    const auto needs = [&](const char* people, const char* studies, const char* buildings) { // of the next age
        if (!next) return;
        reach("Study " + num(next->techs) + " improvements: press T", studies, c.techCount(), next->techs, "", c.tech >= 0);
        const bool room = c.housing >= next->people;
        reach(room ? "Grow to " + num(next->people) + " people" : "Build homes for " + num(next->people) + " people", people, room ? c.people : c.housing, next->people, room ? "" : "dome", room);
        reach("Grow the base to " + num(next->buildings) + " buildings", buildings, c.buildings, next->buildings);
    };

    if (chapter == 0) {
        const bool town = c.buildings > 0 || std::any_of(s.buildings().begin(), s.buildings().end(), [&](const Building& b) { return b.owner == player && b.type; });
        reach("Drag a box around your rovers to select them", "They wait for your orders. Everything begins with them", told.chosen || told.digging || town, 1);
        reach("Right-click the dark rocks or the brown heap", "The crews get out and dig: everything here is made from this", told.digging || town, 1);
        build("solar", "Build a solar field: click its picture below, then open ground", "Everything else needs power");
        build("greenhouse", "Build a greenhouse", "It makes oxygen and food from ice. Your air runs out without it");
        build("extractor", "Build an ice extractor on blue ice", "It never stops digging. Too far? Build a storage on the way first");
        build("battery", "Build a battery", "Homes must stay warm at night, when the solar fields stop");
        if (d.sky.dayTicks && !c.advancing && s.canAdvance(player) != Sim::Blocked::No) {
            const i64 dawn = d.sky.dayTicks - d.sky.startTicks;
            g.push_back({"Come through the first night", "Go on gathering regolith and metals meanwhile. H lists all controls", s.tick() >= dawn, 1, "", !s.night()});
        }
    } else if (chapter == 1) {
        build("dome", "Build a habitat dome", "The first settlers wait for a home");
        build("refinery", "Build a refinery", "It makes metals from the ground under your feet");
        build("lab", "Build a research lab", "Mars asks for things nobody on Earth had to invent");
        way(1);
        needs("They come by themselves when there are homes, air and food", "Pick what you lack most: every study helps for good", "Look at what runs short: power, food or room in the stores");
    } else if (chapter == 2) {
        build("reactor", "Build a nuclear reactor", "Power through night and dust storms, so that nobody has to fear the dark");
        build("pad", "Build a landing pad", "Ships from Earth can land, and people come twice as fast");
        if (s.team() && !s.sites().empty()) reach("Light the old relay masts: send rovers to the flags", "Any of you can do it, and they stay lit for all", s.sitesOf(player), i64(s.sites().size()));
        way(2);
        needs("Homes first, then air and food for all of them", "Better tools let few people do the work of many", "A community needs more than one of most things");
    } else if (chapter == 3) {
        build("atmosphere", "Build an atmosphere plant", "It breathes out the air Mars has lost");
        if (d.climate.on()) {
            g.push_back({"Plant moss: press V and drag over an area", "The first life outdoors. It spreads by itself and makes air", std::min<i64>(squares(Moss) + squares(Bushes) + squares(Trees), 10), 10, "", false, s.stage(SMoss)});
            build("atmosphere", "Build a second atmosphere plant", "Two do it in half the time", 2);
        }
        way(3);
        needs("Many hands will be needed once people can live outside", "A city stands on what its people know", "The base grows towards a town");
        if (d.climate.on()) {
            g.push_back({"Wait for the first rain", "It fills rivers and lakes that have been dry for three billion years", s.climateWet(), 1, "", true});
            g.push_back({"Plant trees: press V and choose the tree", "They give more air than anything else that grows", std::min<i64>(squares(Trees), 10), 10, "", false, s.stage(STrees)});
            g.push_back({"Make the air breathable", s.team() ? "Everything you and your partners build and plant works on it" : "Atmosphere plants and everything green work on it", std::min(s.air() / 10, 100), 100, "", true, true, true});
        }
    } else if (chapter == 4) {
        bool tall = false; // or not in these rules
        for (size_t i = 0; i < d.techs.size(); i++) tall = tall || (d.techs[i].id == "tall" && s.canResearch(player, i) != Sim::Blocked::Known && s.canResearch(player, i) != Sim::Blocked::Closed);
        build("school", "Build a school", "Families wait until there is one. Each is enough for 100 people");
        if (s.crowdComes()) { // at most what this age still needs
            const i64 most = d.window.crowd.people;
            reach("Get ready for the settler ship: homes for " + num(most) + " more", "It lands with the next supply ship. Whoever finds no home, school or doctor flies back", s.crowdRoom(player), most, "dome");
        }
        reach("Build homes for 80 people", "The first families are on their way", std::max(c.housing, c.people), 80, "dome");
        way(4);
        build("clinic", "Build a clinic", "Past 60 people a city needs doctors. Each clinic is enough for 100");
        if (const ColonyParams& p = d.colony; p.cityAge != 255 && p.foodUse) reach("Bring in a second kind of food", "Past 80 people farms alone will not do: plant orchards or send out fishing boats", c.foodOther, i64(p.foodFrom) * p.foodUse * p.foodShare / 100, "orchard");
        build("airport", "Build an airport", "People come by plane in groups, and cargo comes free");
        if (!s.waterPlan().lakes().empty()) build("marina", "Build a marina beside a lake", "Fishing boats bring food without using up ice");
        build("school", "Build a second school", "For more than 100 people one is not enough", 2);
        build("clinic", "Build a second clinic", "For more than 100 people one is not enough", 2);
        reach("Make room for " + num(crowd) + " people" + all, tall ? "More homes, or choose Tall town or Garden town: they hold half as many again" : "A free home and enough food, and somebody will come", room, crowd, "dome");
        reach("Grow to " + num(crowd) + " people" + all, "Everyone who finds a home here has left a crowded Earth behind", s.peopleOf(player), crowd, "", true);
        if (next) {
            reach("Study " + num(next->techs) + " improvements: press T", "A ship needs more knowledge than a town", c.techCount(), next->techs, "", c.tech >= 0);
            reach("Grow the city to " + num(next->buildings) + " buildings", "Only a real city can spare the hands for a ship", c.buildings, next->buildings);
        }
    } else {
        const ShipParams& p = d.colony.ship;
        const std::string ours = s.team() ? "Your share. Every settlement gives as much" : "It flows there from your stores by itself";
        const Building* site = s.launchSite(player);
        std::string kind = "launchsite";
        g.push_back({"Build a launch site on level ground", s.team() ? "One is enough for all of you: the ship is built there" : "The ship to a new world is built there", site || s.shipGone(player), 1, kind});
        if (site && !site->done) g.push_back({"Finish the launch site", "More trucks build it faster", 0, 1, ""});
        const auto given = [&](size_t part) { return c.given[part] / kSupply; };
        const auto part = [&](std::string text, std::string why, i64 have, i64 want) { g.push_back({std::move(text), std::move(why), have, want, "", false, site && site->done}); };
        part("Give metals and regolith for the hull", ours, given(ShipMetals) + given(ShipRegolith), p.need[ShipMetals] + p.need[ShipRegolith]);
        part("Give ice for fuel", "Water split into hydrogen and oxygen: what rockets have always burned", given(ShipIce), p.need[ShipIce]);
        part("Give food for the journey", "Titan is years away. Farms, orchards and boats must bring more than people eat", given(ShipFood), p.need[ShipFood]);
        if (s.team()) g.push_back({"Wait until every partner has given their share", "Click the launch site to see who is how far", s.shipStage(player) >= ShipCrew, 1, "", true});
        g.push_back({"Four people go on board", "They have volunteered. Four came, four go on", s.shipCrew(player), p.crew, "", true});
        const Sim::Launch now = s.canLaunch(player);
        g.push_back({"Launch the ship: click the launch site", now == Sim::Launch::Storm ? "It waits until the storm is over" : s.team() ? "Anyone of you can give the word, and all of you fly it" : "You choose the moment, and fly it yourself", s.shipGone(player), 1, "", false, now != Sim::Launch::NotReady});
    }
    if (next && chapter + 1 < kChapters) {
        Goal a{"", chapterText(chapter + 1).question, 0, 1, ""};
        const Sim::Blocked b = s.canAdvance(player);
        if (c.advancing) { a.text = "The " + next->name + " age begins in " + num((c.advancing + kTicksPerSecond - 1) / kTicksPerSecond) + " s"; }
        else if (b == Sim::Blocked::No) a.text = "Press T, then Advance to " + next->name;
        else if (b == Sim::Blocked::Supplies) {
            static const char* const names[kResources] = {"ice", "regolith", "metals"};
            std::string lack; a.want = 0;
            for (size_t r = 0; r < kResources; r++) {
                const i64 want = next->cost[r], have = std::min<i64>(c.whole(Resource(r)), want);
                a.have += have; a.want += want;
                if (have < want) lack += (lack.empty() ? "" : ", ") + num(want) + " " + names[r];
            }
            a.have = std::min(a.have, a.want - 1);
            a.text = "Gather for the " + next->name + " age: " + lack; a.why = "Send rovers with a right-click. Too little room? Build a storage";
        } else { a.text = "Get ready for the " + next->name + " age: press T"; a.why = "The panel shows what is still missing"; a.wait = true; }
        g.push_back(std::move(a));
    }
    return g;
}
std::string waitsFor(const Sim& s, u8 player) {
    if (!s.hasColony()) return "";
    const Colony& c = s.colony(player);
    switch (c.waits) {
    case CSchool: return c.taught ? "New people wait for one more school" : "New people wait for a school";
    case CClinic: return c.cared ? "New people wait for one more clinic" : "New people wait for a clinic";
    case CFood: return c.foodOther ? "New people wait for more of another food: orchards or fishing boats" : "New people wait for a second kind of food: an orchard or fishing boats";
    default: return "";
    }
}
std::string shipSays(const Sim& s, u8 player) {
    static const char* const now[] = {"The hull is being built", "The tanks are being filled", "Food is being loaded", "The crew goes on board", "The ship is ready"};
    static const char* const lack[] = {"The stores have no metals or regolith to spare", "The stores have no ice to spare", "There is no food to spare"};
    const Building* site = s.launchSite(player);
    if (!site || !site->done) return "";
    const Colony& c = s.colony(player);
    const ShipStage own = s.ownStage(c);
    switch (c.ship) {
    case ShipFlows: return now[own];
    case ShipShort: return lack[std::min<int>(own, 2)];
    case ShipPaused: return "You keep your supplies for now";
    case ShipIdle: return "The launch site stands still: it needs power and crew";
    case ShipTooEarly: return "You can help from the Space age on";
    case ShipWaits: return "Your share is done. The others are still at it";
    case ShipDone: return s.canLaunch(player) == Sim::Launch::Storm ? "The ship waits until the storm is over" : now[ShipReady];
    case ShipAway: return "The ship is on its way to Titan";
    default: return "";
    }
}
int nextGoal(const std::vector<Goal>& g) {
    for (const bool wait : {false, true}) for (size_t i = 0; i < g.size(); i++) {
        if (!g[i].done() && g[i].open && g[i].wait == wait) return int(i);
    }
    return -1;
}
} // namespace rf
