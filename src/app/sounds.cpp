// What is heard: work, engines and weather where they happen, and a short sound for news.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
// How loud something is from the camera: 1 right beside it, about half at the usual height
float Game::nearness(glm::vec3 p) const { const float d = glm::length(p - cam_.eye) / 58; return 1 / (1 + d * d); }

void Game::hear(Sound s, float volume, float pitch) { if (audio && !quiet_) audio->play(s, volume, 0, pitch); }
void Game::hearAt(Sound s, glm::vec3 p, float volume, float pitch) {
    if (!audio || quiet_) return;
    const float v = nearness(p) * volume;
    if (v < 0.02f) return;
    glm::vec2 q;
    const float pan = cam_.project(p, q) ? std::clamp((q.x / size_.x - 0.5f) * 1.5f, -0.85f, 0.85f) : 0;
    audio->play(s, v, pan, pitch);
}
void Game::setVolume(int v) {
    volume_ = std::clamp(v, 0, 2);
    if (audio) audio->master(volume_ == 2 ? 0.9f : volume_ == 1 ? 0.3f : 0.f);
}

void Game::hearEvent(const Event& e) {
    const bool me = e.player == me_;
    switch (e.type) {
    case EventType::SiteTaken: hear(me || sim_.team() ? Sound::Claimed : Sound::Warning, 0.6f); return;
    case EventType::ColonyOut: if (me && sim_.result().how == Win::None) hear(Sound::Lose, 0.8f); return;
    case EventType::GameOver: if (sim_.contest()) hear(me ? Sound::Win : Sound::Lose, 0.8f); return;
    default: break;
    }
    if (!me && !(e.player == kNobody && forEveryone(e.type))) return;
    switch (e.type) {
    case EventType::Refused: hear(Sound::Refuse, 0.6f); break;
    case EventType::Finished: hear(Sound::Built, 0.6f); break;
    case EventType::Supplied: if (e.player == me_) hear(Sound::Arrived, 0.6f); break;
    case EventType::PlaneCame: if (e.detail) hear(Sound::Arrived, 0.6f); break;
    case EventType::Arrived: hear(Sound::Arrived, 0.6f); break;
    case EventType::Lost: hear(Sound::Lost, 0.8f); break;
    case EventType::DepositEmpty: case EventType::Lacking: case EventType::SiteLost: hear(Sound::Warning, 0.6f); break;
    case EventType::AgeReached: hear(Sound::Age, 0.7f); break;
    case EventType::ShipLeft: return; // the launch has sounds of its own
    case EventType::ShipGrew: hear(e.detail == ShipReady ? Sound::Win : Sound::Built, 0.8f); break;
    case EventType::TechDone: hear(Sound::Research, 0.6f); break;
    case EventType::RoverBuilt: case EventType::BoatBuilt: hear(Sound::RoverReady, 0.6f); break;
    case EventType::Damaged: hear(Sound::Warning, 0.7f); break;
    case EventType::StormSoon: hear(Sound::StormWarning, 0.7f); break;
    case EventType::StormBegan: hear(Sound::Thunder, 0.8f); break;
    case EventType::StageReached: hear(Sound::Research, 0.6f); break;
    case EventType::RainSoon: if (e.detail) hear(Sound::StormWarning, 0.5f); break;
    case EventType::RainBegan: if (e.detail) hear(Sound::Thunder, 0.8f); break;
    case EventType::ShipCame: hear(Sound::Arrived, 0.7f); break;
    case EventType::WindowBegan: if (e.object == 1) hear(Sound::Research, 0.6f); break;
    case EventType::ForecastCame: hear(Sound::Warning, 0.6f); break;
    case EventType::CrowdCame: hear(e.object ? Sound::Arrived : Sound::Warning, 0.8f); break;
    case EventType::Nightfall: hear(Sound::Night, 0.6f); break;
    default: break;
    }
}

float Game::digPhase(size_t unit, int person) const { return std::fmod(time_ * 6.5f + float(unit) * 1.7f + (person ? 2.1f : 0.f), glm::two_pi<float>()); }

void Game::updateSound(float dt) {
    if (!audio) return;
    const bool waiting = frozen(); // the game stands still behind a question
    constexpr float strike = 4.5f;                // the pick is almost down
    float engines = 0, speed = 0, weight = 0, rotors = 0;
    for (size_t i = 0; i < views_.size(); i++) {
        View& v = views_[i];
        const Unit& u = sim_.units()[i];
        const i32 had = v.cargo;
        v.cargo = u.work.cargo;
        if (!v.seen) continue;
        const float near = nearness(v.pos);
        if (sim_.flies(u)) rotors += near * near * v.rotor;
        else if (u.state == UnitState::Moving && u.speed > 0) {
            const float k = std::min(1.f, float(u.speed) / float(std::max(1, sim_.typeOf(u).speed)));
            engines += near * near * k; speed += near * k; weight += near;
        }
        if (waiting) continue;
        if (had > 0 && !v.cargo && u.work.job != Job::Build) hearAt(Sound::Unload, v.pos, 0.75f, 0.92f + 0.16f * rnd());
        if (near < 0.03f) continue;
        if (sim_.flies(u) && u.work.job == Job::Build && u.work.phase == Phase::Load && !u.grounded && rnd() < dt * 0.6f) hearAt(rnd() < 0.5f ? Sound::Weld : Sound::Wrench, v.pos, 0.6f, 0.94f + 0.12f * rnd());
        for (int k = 0; k < kCrew; k++) {
            if (v.crew[k].what != CrewPose::Working) continue;
            const float now = digPhase(i, k), before = std::fmod(now - dt * 6.5f + glm::two_pi<float>(), glm::two_pi<float>());
            if (!(before < strike && now >= strike)) continue;      // in time with the swing you see
            const glm::vec3 at(v.crew[k].goal.x, v.pos.y, v.crew[k].goal.y);
            const float pitch = 0.94f + 0.12f * rnd(), loud = 0.5f + 0.25f * rnd();
            if (u.work.job == Job::Build) {
                const float dice = rnd();
                hearAt(dice < 0.62f ? Sound::Hammer : dice < 0.86f ? Sound::Wrench : Sound::Weld, at, loud, pitch);
            } else if (const Deposit* d = sim_.findDeposit(u.work.deposit)) hearAt(d->kind == Ice ? Sound::DigIce : d->kind == Metals ? Sound::DigMetal : Sound::DigSoil, at, loud, pitch);
        }
    }
    float machines = waiting ? 0.f : rotors; // drones hum
    if (sim_.hasColony()) for (const Building& b : shown_)
        if (b.done && b.running == Running::Working && sim_.typeOf(b).powerUse && sim_.colony(b.owner).speed > 0 && sim_.visible(me_, b.pos)) { const float n = nearness(sitePoint(b.pos)); machines += n * n; }
    if (away()) machines = voyagePart() == 2 || (leaving() && !launching()) ? 0.7f : 0;            // the ship hums on its way
    const float quiet = voyagePart() == 0 && (leaving() ? overCity() : voyagePage() > 0) ? 0.5f : voyagePart() == 1 ? 0.5f * std::exp(-launching()->pos.y / 5000) : voyage_ ? 0.f : 1.f; // no wind in space
    audio->music(voyagePart() == 0 && !leaving() ? voyagePage() : -1, 0.8f, voyage_ && voyage_->paused); // the story from Earth has music, one piece for each scene
    const Landing* ship = flying();
    const rf::Launch* rocket = launching();
    const float jets = flightPaused() ? 0.f : ship && ship->end == Landing::End::Flying ? ship->engine : rocket && rocket->end != rf::Launch::End::Lost ? rocket->engine : crossing() ? 0.18f * std::abs(crossing()->push) : 0.f;
    audio->loop(Sound::Rocket, (rocket ? 0.95f : 0.75f) * jets, (rocket ? 0.68f : 0.9f) + 0.15f * jets);
    const float calm = waiting ? 0.4f : 1.f;
    audio->loop(Sound::Engine, 0.55f * std::min(1.f, std::sqrt(engines)) * (waiting ? 0.f : 1.f), 0.7f + 0.5f * (weight > 0 ? speed / weight : 0.f));
    float wings = 0, props = 0;
    if (!waiting && !away()) for (const Flights& f : flights_) if (const Airfield* a = sim_.airfield(f.airport)) for (bool next : {false, true}) if (next ? a->coming : a->was) if (const PlanePose p = f.way.at(flightTime(*a, next)); p.there && p.prop > 0) {
        const float n = nearness(p.pos) * p.size * (0.45f + 0.55f * std::min(1.f, p.speed / 25)) * std::min(1.f, p.prop / 9);
        wings += n * n; props = std::max(props, p.prop / 9);
    }
    audio->loop(Sound::Plane, 0.75f * std::min(1.f, std::sqrt(wings)), 0.75f + 0.25f * props);
    audio->loop(Sound::Hum, 0.30f * std::min(1.f, std::sqrt(machines)) * calm);
    // The wind rises while a storm is on its way
    const u32 from = sim_.weather().from, tick = sim_.tick();
    const float coming = sim_.hasColony() && !sim_.storm() && from > tick && from - tick < u32(sim_.data().sky.warning) ? 1 - float(from - tick) / float(std::max(1, sim_.data().sky.warning)) : 0;
    audio->loop(Sound::Wind, (0.22f + 0.5f * coming) * (1 - 0.6f * stormShown_) * calm * quiet, 1 + 0.25f * coming);
    audio->loop(Sound::Storm, 0.85f * stormShown_ * calm, 1);
    const float rain = voyage_ && !overCity() ? 0.f : float(sim_.rain()) / 1000;
    audio->loop(Sound::Rain, 0.6f * rain * calm, 1);
    float since = 99; // thunder follows its flash
    Renderer::lightning(time_, sim_.thunder() ? rain : 0, &since);
    if (since >= 1.1f && thunderSince_ < 1.1f && !waiting) audio->play(Sound::Thunder, 0.45f + 0.35f * rnd(), rnd() * 1.4f - 0.7f, 0.8f + 0.3f * rnd());
    thunderSince_ = since;
    thunderIn_ -= dt;
    if (stormShown_ > 0.7f && !waiting && thunderIn_ <= 0) { thunderIn_ = 6 + 9 * rnd(); audio->play(Sound::Thunder, 0.35f + 0.35f * rnd(), rnd() * 1.4f - 0.7f, 0.8f + 0.3f * rnd()); }
    audio->advance(dt);
}

void Game::drawSpeaker(UiCanvas& ui, float x, float y, float s) { // x, y: middle
    const bool over = std::abs(mouse_.x - x) < 15 * s && std::abs(mouse_.y - y) < 18 * s;
    const uint32_t c = volume_ ? rgba(over ? 0x7dffd0 : 0xf6ece4) : rgba(0xffc861);
    ui.rect(x - 10 * s, y - 3 * s, 5 * s, 6 * s, c);
    for (int i = 0; i < 6; i++) ui.rect(x - 5 * s + float(i) * s, y - (3 + float(i)) * s, s * 1.05f, (6 + 2 * float(i)) * s, c);
    if (!volume_) { ui.line({x + 4 * s, y - 4 * s}, {x + 11 * s, y + 4 * s}, 2 * s, c); ui.line({x + 11 * s, y - 4 * s}, {x + 4 * s, y + 4 * s}, 2 * s, c); }
    for (int w = 0; w < volume_; w++) for (int i = 0; i < 6; i++) {
        const float r = (6 + 4.5f * float(w)) * s, a = -0.9f + 0.3f * float(i), b = a + 0.3f;
        ui.line({x + std::cos(a) * r, y + std::sin(a) * r}, {x + std::cos(b) * r, y + std::sin(b) * r}, 1.8f * s, c);
    }
    buttons_.push_back({{x - 15 * s, y - 20 * s, 30 * s, 40 * s}, Volume});
}
} // namespace rf
