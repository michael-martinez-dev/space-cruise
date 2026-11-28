#include "cruise/model.hpp"
#include <limits>
#include <sstream>
#include <stdexcept>
namespace cruise {
bool circles(Vec a, double ar, Vec b, double br) {
    const auto dx = a.x - b.x, dy = a.y - b.y, r = ar + br;
    return dx * dx + dy * dy <= r * r;
}
void Config::validate() const {
    const double values[] = {width,         height,    shipY,        shipRadius, pointsPerFloor,
                             scoreRate,     minDrain,  drainDivisor, maxFuel,    refuel,
                             planet2Refuel, countdown, dying,        step,       maxFrame,
                             spawnBase,     minSpawn,  maxFuelGap,   spacing,    minObjectSpeed,
                             maxObjectSpeed};
    for (auto v : values)
        if (!std::isfinite(v) || v <= 0)
            throw std::invalid_argument("Configuration must be finite and positive");
    if (!std::isfinite(fuelSpawnChance) || fuelSpawnChance < 0 || fuelSpawnChance > 1 ||
        !std::isfinite(planet2Share) || planet2Share < 0 || planet2Share > 1 || width > 4096 ||
        height > 8192 || minObjectSpeed < 1 || maxObjectSpeed > 100 || maxFuelGap > 120 ||
        spawnBase > 3600 || step * maxSpeed * maxObjectSpeed > shipRadius || lowSpeed < 1 ||
        maxSpeed > 100 || lowSpeed > initialSpeed || initialSpeed > maxSpeed || lives < 1 ||
        lives > 100 || maxObjects < 1 || maxObjects > 10000 || starCount > 10000 || step < .001 ||
        maxFrame < step || maxFrame > 1 || shipY >= height || width < 4 * shipRadius ||
        minObjectSpeed > maxObjectSpeed || minSpawn > maxFuelGap ||
        maxFuelGap > maxFuel / std::max(minDrain, maxSpeed / drainDivisor) / 2)
        throw std::invalid_argument("Configuration bounds inconsistent");
}
std::uint64_t Run::points() const {
    // A deliberately conservative cap keeps conversion defined even at extreme scores.
    return static_cast<std::uint64_t>(std::clamp(score, 0.0, 1e15));
}
Model::Model(Config cfg, std::uint32_t seed) : cfg_(cfg), rng_(seed) {
    cfg_.validate();
}
double Model::random(double low, double high) {
    // mt19937 has a specified sequence; avoid implementation-dependent distributions.
    return low + (high - low) * (static_cast<double>(rng_()) / 4294967296.0);
}
void Model::newLife() {
    run_.objects.clear();
    run_.stars.clear();
    run_.stars.reserve(cfg_.starCount);
    for (std::size_t i = 0; i < cfg_.starCount; ++i)
        run_.stars.push_back({{random(0, cfg_.width), random(0, cfg_.height)}, random(1, 5)});
    run_.fuel = cfg_.maxFuel;
    run_.spawnTimer = 0;
    run_.fuelGap = 0;
    notice_.clear();
    noticeTimer_ = 0;
    timer_ = cfg_.countdown;
    state_ = State::Countdown;
}
void Model::command(Command c) {
    if (state_ == State::Exit)
        return;
    if (c == Command::Quit) {
        state_ = State::Exit;
        return;
    }
    if (c == Command::Menu) {
        state_ = State::Title;
        return;
    }
    if (c == Command::Back) {
        if (state_ == State::Playing || state_ == State::Countdown || state_ == State::Dying)
            background();
        else if (state_ == State::Paused) {
        } // Back must not silently resume a suspended run.
        else
            state_ = State::Title;
        return;
    }
    if (c == Command::Play && (state_ == State::Title || state_ == State::GameOver))
        c = Command::Restart;
    if (c == Command::Restart &&
        (state_ == State::Title || state_ == State::Paused || state_ == State::GameOver)) {
        run_ = Run{};
        run_.lives = cfg_.lives;
        run_.requested = cfg_.initialSpeed;
        run_.floor = cfg_.lowSpeed;
        newLife();
        return;
    }
    if (c == Command::Pause) {
        background();
        return;
    }
    if (c == Command::Resume && state_ == State::Paused) {
        state_ = resume_;
        return;
    }
    if (state_ == State::Title) {
        if (c == Command::BestScore)
            state_ = State::BestScore;
        if (c == Command::Settings)
            state_ = State::Settings;
        if (c == Command::Credits)
            state_ = State::Credits;
    }
    if (state_ != State::Playing)
        return;
    if (c == Command::Left)
        run_.heading = std::max(-1, run_.heading - 1);
    if (c == Command::Right)
        run_.heading = std::min(1, run_.heading + 1);
    if (c == Command::Faster)
        run_.requested = std::min(cfg_.maxSpeed, run_.speed() + 1);
    if (c == Command::Slower) {
        if (run_.speed() <= run_.floor) {
            notice_ = "Minimum speed reached";
            noticeTimer_ = 1.5;
        }
        run_.requested = std::max(run_.floor, run_.speed() - 1);
    }
}
void Model::background() {
    if (state_ == State::Playing || state_ == State::Countdown || state_ == State::Dying) {
        resume_ = state_;
        state_ = State::Paused;
    }
}
void Model::damage() {
    --run_.lives;
    state_ = State::Dying;
    timer_ = cfg_.dying;
    notice_ = "Ship lost";
}
void Model::addObject(Object o) {
    if (!std::isfinite(o.position.x) || !std::isfinite(o.position.y) || !std::isfinite(o.speed) ||
        !std::isfinite(o.radius) || o.speed <= 0 || o.radius <= 0)
        throw std::invalid_argument("Invalid object");
    if (run_.objects.size() < cfg_.maxObjects)
        run_.objects.push_back(o);
}
namespace {
// A constructive route: turn toward the planet, then straighten when aligned.
// Parameterize by planet travel distance, so the geometry is independent of speed.
bool fuelRouteClear(const Object &planet, const std::vector<Object> &objects, const Config &cfg) {
    const double distance = cfg.shipY - planet.position.y;
    const double lateral = planet.position.x - cfg.width / 2;
    if (distance <= 0 || std::abs(lateral) > distance - 80)
        return false; // reserve a reaction margin before the intercept
    const double heading = lateral < 0 ? -1 : 1;
    const int samples = static_cast<int>(std::ceil(distance / 8));
    for (int sample = 0; sample <= samples; ++sample) {
        const double travel = std::min(distance, sample * 8.0);
        for (const auto &obstacle : objects) {
            if (obstacle.kind != Kind::Asteroid || obstacle.consumed)
                continue;
            const double ratio = obstacle.speed / planet.speed;
            Vec projected{obstacle.position.x -
                              heading * std::min(travel, std::abs(lateral)) * ratio,
                          obstacle.position.y + travel * ratio};
            // Inflate by the sampling stride: never skip a narrow crossing.
            if (circles({cfg.width / 2, cfg.shipY}, cfg.shipRadius + 8, projected, obstacle.radius))
                return false;
        }
    }
    return true;
}
} // namespace
void Model::spawn() {
    if (run_.objects.size() >= cfg_.maxObjects)
        return;
    bool fuel = run_.fuelGap >= cfg_.maxFuelGap || random(0, 1) < cfg_.fuelSpawnChance;
    // Reserve one capacity slot for the next fuel opportunity.
    if (!fuel && run_.objects.size() + 1 >= cfg_.maxObjects)
        fuel = true;
    const Kind kind =
        fuel ? (random(0, 1) < cfg_.planet2Share ? Kind::Planet2 : Kind::Planet) : Kind::Asteroid;
    for (int attempt = 0; attempt < 24; ++attempt) {
        const double radius = fuel ? 24 : 20;
        Object candidate{kind,
                         {random(radius + 24, cfg_.width - radius - 24), -radius},
                         random(cfg_.minObjectSpeed, cfg_.maxObjectSpeed),
                         radius,
                         false};
        bool safe = true;
        for (const auto &o : run_.objects) {
            // Fuel needs non-overlap; decorative spacing must not starve its deadline.
            const double gap = fuel ? 8 : cfg_.spacing;
            if (circles(candidate.position, radius + gap, o.position, o.radius))
                safe = false;
        }
        if (!safe)
            continue;
        if (fuel && !fuelRouteClear(candidate, run_.objects, cfg_))
            continue;
        if (!fuel) {
            // A later asteroid must not invalidate an already offered fuel route.
            auto trial = run_.objects;
            trial.push_back(candidate);
            for (const auto &planet : run_.objects)
                if (isPlanet(planet.kind) && planet.position.y < cfg_.shipY - 80 &&
                    fuelRouteClear(planet, run_.objects, cfg_) &&
                    !fuelRouteClear(planet, trial, cfg_))
                    safe = false;
        }
        if (!safe)
            continue;
        run_.objects.push_back(candidate);
        if (fuel)
            run_.fuelGap = 0;
        return;
    }
    // Unsafe random draws are retried on the next tick once the fuel deadline is due.
}
void Model::update(double dt) {
    if (!std::isfinite(dt) || dt <= 0 || dt > cfg_.step + 1e-12)
        return;
    if (state_ == State::Countdown || state_ == State::Dying) {
        timer_ = std::max(0.0, timer_ - dt);
        if (timer_ < 1e-9) {
            if (state_ == State::Countdown)
                state_ = State::Playing;
            else if (run_.lives == 0)
                state_ = State::GameOver;
            else
                newLife();
        }
        return;
    }
    if (state_ != State::Playing)
        return;
    noticeTimer_ = std::max(0.0, noticeTimer_ - dt);
    if (noticeTimer_ == 0)
        notice_.clear();
    run_.fuel =
        std::max(0.0, run_.fuel - std::max(cfg_.minDrain, run_.speed() / cfg_.drainDivisor) * dt);
    // Terminal effects take priority over collection, scoring and spawning.
    bool hit = run_.fuel <= 0;
    for (auto &o : run_.objects) {
        const double travel = o.speed * run_.speed() * dt;
        o.position.y += travel;
        o.position.x -= run_.heading * travel; // Left heading moves the world right.
        if (!o.consumed &&
            circles({cfg_.width / 2, cfg_.shipY}, cfg_.shipRadius, o.position, o.radius) &&
            o.kind == Kind::Asteroid)
            hit = true;
    }
    if (hit) {
        damage();
        return;
    }
    for (auto &o : run_.objects) {
        if (!o.consumed && isPlanet(o.kind) &&
            circles({cfg_.width / 2, cfg_.shipY}, cfg_.shipRadius, o.position, o.radius)) {
            o.consumed = true;
            const double amount = o.kind == Kind::Planet2 ? cfg_.planet2Refuel : cfg_.refuel;
            run_.fuel = std::min(cfg_.maxFuel, run_.fuel + amount);
            std::ostringstream message;
            message << "+" << amount << " fuel";
            notice_ = message.str();
            noticeTimer_ = 1.5;
        }
    }
    run_.score = std::min(1e15, run_.score + run_.speed() * cfg_.scoreRate * dt);
    const double bands = std::floor(run_.score / cfg_.pointsPerFloor);
    run_.floor = std::max(run_.floor, static_cast<int>(std::min(static_cast<double>(cfg_.maxSpeed),
                                                                cfg_.lowSpeed + bands)));
    run_.requested = std::clamp(run_.requested, run_.floor, cfg_.maxSpeed);
    std::erase_if(run_.objects, [&](const Object &o) {
        return o.consumed || o.position.y > cfg_.height + o.radius || o.position.x < -o.radius ||
               o.position.x > cfg_.width + o.radius;
    });
    run_.spawnTimer += dt;
    run_.fuelGap += dt;
    const double interval = std::max(cfg_.minSpawn, cfg_.spawnBase / run_.speed());
    if (run_.spawnTimer >= interval || run_.fuelGap >= cfg_.maxFuelGap) {
        run_.spawnTimer = 0;
        spawn();
    }
    for (auto &s : run_.stars) {
        const double travel = run_.speed() * 15 * dt / s.depth;
        s.position.y = std::fmod(s.position.y + travel, cfg_.height);
        s.position.x = std::fmod(s.position.x - run_.heading * travel + cfg_.width, cfg_.width);
    }
}
} // namespace cruise
