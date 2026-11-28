#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace cruise {
struct Vec {
    double x{}, y{};
    bool operator==(const Vec &) const = default;
};
bool circles(Vec a, double ar, Vec b, double br);
enum class State {
    Title,
    Countdown,
    Playing,
    Paused,
    Dying,
    GameOver,
    BestScore,
    Settings,
    Credits,
    Exit
};
enum class Command {
    Left,
    Right,
    Faster,
    Slower,
    Play,
    Pause,
    Resume,
    Restart,
    Menu,
    Back,
    BestScore,
    Settings,
    Credits,
    Quit
};
enum class Kind { Asteroid, Planet, Planet2 };
constexpr bool isPlanet(Kind kind) {
    return kind == Kind::Planet || kind == Kind::Planet2;
}
struct Config {
    double width = 480, height = 800, shipY = 640, shipRadius = 18;
    int initialSpeed = 4, lowSpeed = 1, maxSpeed = 42, lives = 3;
    double pointsPerFloor = 100, scoreRate = .5, minDrain = .5, drainDivisor = 4;
    double maxFuel = 100, refuel = 25, planet2Refuel = 10, countdown = 3, dying = 1;
    double fuelSpawnChance = .55, planet2Share = .55;
    double step = 1.0 / 60, maxFrame = .25;
    double spawnBase = 20, minSpawn = .8, maxFuelGap = 4, spacing = 90;
    double minObjectSpeed = 10, maxObjectSpeed = 15;
    std::size_t maxObjects = 48, starCount = 100;
    void validate() const;
};
struct Object {
    Kind kind{};
    Vec position{};
    double speed{}, radius{};
    bool consumed{};
    bool operator==(const Object &) const = default;
};
struct Star {
    Vec position;
    double depth;
    bool operator==(const Star &) const = default;
};
struct Run {
    int lives = 3, requested = 4, floor = 1, heading = 0;
    double fuel = 100, score = 0, spawnTimer = 0, fuelGap = 0;
    std::vector<Object> objects;
    std::vector<Star> stars;
    int speed() const {
        return std::max(requested, floor);
    }
    std::uint64_t points() const;
};
// Rendering reads this model; every mutation goes through commands or update().
class Model {
    Config cfg_;
    Run run_;
    State state_ = State::Title, resume_ = State::Playing;
    std::mt19937 rng_;
    double timer_{};
    std::string notice_;
    double noticeTimer_{};
    double random(double low, double high);
    void newLife();
    void spawn();
    void damage();

  public:
    explicit Model(Config cfg = {}, std::uint32_t seed = 1);
    const Config &config() const {
        return cfg_;
    }
    const Run &run() const {
        return run_;
    }
    State state() const {
        return state_;
    }
    double timer() const {
        return timer_;
    }
    const std::string &notice() const {
        return notice_;
    }
    void command(Command command);
    void background();
    void update(double seconds);
    // Deterministic scenario injection used by regression tests and replay tools.
    void addObject(Object object);
};
class Clock {
    double accumulator_{};

  public:
    void reset() {
        accumulator_ = 0;
    }
    template <class F> void advance(double elapsed, const Config &cfg, F update) {
        if (!std::isfinite(elapsed) || elapsed < 0)
            return;
        accumulator_ += std::min(elapsed, cfg.maxFrame);
        const int limit = static_cast<int>(std::ceil(cfg.maxFrame / cfg.step));
        for (int i = 0; accumulator_ + 1e-12 >= cfg.step && i < limit; ++i) {
            accumulator_ -= cfg.step;
            if (!update(cfg.step)) {
                reset();
                break;
            }
        }
    }
};
} // namespace cruise
