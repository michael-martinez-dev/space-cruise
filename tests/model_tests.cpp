#include "cruise/input.hpp"
#include "cruise/model.hpp"
#include "cruise/save.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace cruise;
namespace {
int checks = 0;
void check(bool ok, const char *msg) {
    ++checks;
    if (!ok)
        throw std::runtime_error(msg);
}
void steps(Model &m, int n) {
    for (int i = 0; i < n; ++i)
        m.update(m.config().step);
}
void launch(Model &m) {
    m.command(Command::Play);
    steps(m, 180);
    check(m.state() == State::Playing, "countdown completes");
}
Object contact(const Model &m, Kind kind) {
    return {kind, {m.config().width / 2, m.config().shipY}, 1, 20, false};
}
void damageReset() {
    Model m;
    launch(m);
    steps(m, 10);
    m.addObject(contact(m, Kind::Asteroid));
    m.addObject(contact(m, Kind::Asteroid));
    auto score = m.run().score;
    m.update(1. / 60);
    check(m.run().lives == 2 && m.state() == State::Dying, "two collisions cost one life");
    check(m.run().score == score, "death step no score");
    const auto dyingTimer = m.timer();
    m.command(Command::Pause);
    steps(m, 120);
    check(m.timer() == dyingTimer && m.run().lives == 2, "pause freezes death transition");
    m.command(Command::Resume);
    steps(m, 60);
    check(m.state() == State::Countdown, "death leads to countdown");
    const auto countdownTimer = m.timer();
    m.background();
    steps(m, 120);
    check(m.timer() == countdownTimer, "background freezes countdown");
    m.command(Command::Resume);
    check(m.run().stars.size() == 100 && m.run().objects.empty(), "life scene rebuilt");
    check(m.run().score == score && m.run().fuel == 100, "life reset retains score restores fuel");
    steps(m, 180);
    m.command(Command::Right);
    m.command(Command::Faster);
    m.command(Command::Pause);
    m.command(Command::Restart);
    check(m.run().heading == 0 && m.run().requested == 4 && m.run().floor == 1 &&
              m.run().lives == 3 && m.run().score == 0,
          "fresh run resets everything");
    for (int life = 0; life < 3; ++life) {
        steps(m, 180);
        m.addObject(contact(m, Kind::Asteroid));
        m.update(1. / 60);
        check(m.state() == State::Dying, "last life also shows death");
        steps(m, 60);
    }
    check(m.state() == State::GameOver, "zero lives game over");
    m.command(Command::Play);
    check(m.state() == State::Countdown && m.run().lives == 3, "replay");
    Config c;
    c.maxFuel = .001;
    c.refuel = .001;
    c.minSpawn = .00001;
    c.maxFuelGap = .00001;
    Model empty(c);
    launch(empty);
    empty.addObject(contact(empty, Kind::Asteroid));
    empty.update(c.step);
    check(empty.run().lives == 2 && empty.run().fuel == 0, "fuel plus asteroid deduplicated");
}
void rules() {
    Config c;
    c.pointsPerFloor = 1;
    Model m(c);
    launch(m);
    for (int i = 0; i < 40; ++i)
        m.command(Command::Slower);
    check(m.run().speed() == 1, "speed lower bound");
    steps(m, 60);
    check(m.run().fuel < 100, "speed one drains fuel");
    check(std::abs(m.run().score - .5) < 1e-8, "fractional scoring");
    steps(m, 61);
    check(m.run().floor >= 2 && m.run().requested >= 2, "floor normalizes request");
    int speed = m.run().speed();
    m.command(Command::Faster);
    check(m.run().speed() == speed + 1, "increase visibly changes effective speed");
    for (int i = 0; i < 100; ++i) {
        m.command(Command::Faster);
    }
    check(m.run().speed() == 42, "max speed");
    for (int i = 0; i < 100; ++i) {
        m.command(Command::Slower);
    }
    check(m.run().speed() == m.run().floor && !m.notice().empty(), "floor and feedback");
    m.addObject(contact(m, Kind::Planet));
    m.update(c.step);
    check(m.run().fuel <= 100 && m.run().objects.empty(), "planet consumed once and capped");
    double fuel = m.run().fuel;
    m.update(c.step);
    check(m.run().fuel < fuel, "collection not repeated");
    Model fast;
    launch(fast);
    for (int i = 0; i < 30; ++i)
        fast.command(Command::Faster);
    steps(fast, 60);
    check(fast.run().score > 10, "higher speed earns faster");
    Run huge;
    huge.score = 1e30;
    check(huge.points() == 1000000000000000ULL, "wide score bounded conversion");
    Config hugeConfig;
    hugeConfig.scoreRate = 1e300;
    Model saturated(hugeConfig);
    launch(saturated);
    saturated.update(1.0 / 60);
    check(saturated.run().floor == 42 && saturated.run().points() == 1000000000000000ULL,
          "extreme score clamps before narrowing floor");
    Config bad;
    bad.drainDivisor = 0;
    bool rejected = false;
    try {
        Model invalid(bad);
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    check(rejected, "invalid tuning rejected");
}
void timing() {
    Model m;
    launch(m);
    steps(m, 150);
    m.command(Command::Pause);
    auto r = m.run();
    steps(m, 600);
    check(m.run().score == r.score && m.run().fuel == r.fuel && m.run().objects == r.objects &&
              m.run().stars == r.stars && m.run().spawnTimer == r.spawnTimer,
          "pause freezes all state");
    m.command(Command::Resume);
    check(m.state() == State::Playing, "resume");
    m.background();
    check(m.state() == State::Paused, "background pauses");
    m.command(Command::Back);
    check(m.state() == State::Paused, "back cannot auto-resume");
    Clock clock;
    int n = 0;
    clock.advance(60, m.config(), [&](double) {
        ++n;
        return true;
    });
    check(n == 15, "bounded catch-up");
    clock.reset();
    n = 0;
    clock.advance(1. / 120, m.config(), [&](double) {
        ++n;
        return true;
    });
    check(n == 0, "retain remainder");
    clock.advance(1. / 120, m.config(), [&](double) {
        ++n;
        return true;
    });
    check(n == 1, "two half frames one tick");
    clock.advance(.25, m.config(), [&](double) {
        ++n;
        return false;
    });
    check(n == 2, "transition breaks catch-up");
    m.command(Command::Menu);
    m.command(Command::Settings);
    check(m.state() == State::Settings, "settings navigation");
    m.command(Command::Back);
    check(m.state() == State::Title, "back navigation");
    m.command(Command::Quit);
    m.command(Command::Play);
    check(m.state() == State::Exit, "exit terminal");
}
void deterministic() {
    std::vector<Run> runs;
    for (int fps : {30, 60, 120}) {
        Model m({}, 1234);
        launch(m);
        Clock clock;
        for (int frame = 0; frame < fps * 5; ++frame)
            clock.advance(1. / fps, m.config(), [&](double dt) {
                m.update(dt);
                return true;
            });
        runs.push_back(m.run());
    }
    for (auto &r : runs)
        check(r.objects == runs[0].objects && r.stars == runs[0].stars &&
                  r.score == runs[0].score && r.fuel == runs[0].fuel,
              "30/60/120 deterministic outcomes");
    Model a({}, 42), b({}, 42), c({}, 43);
    launch(a);
    launch(b);
    launch(c);
    steps(a, 700);
    steps(b, 700);
    steps(c, 700);
    check(a.run().objects == b.run().objects && a.run().stars == b.run().stars,
          "same seed reproduces world");
    check(a.run().stars != c.run().stars, "different seed changes world");
}
void gestures() {
    Gesture g;
    auto swipe = [&](Vec p, double t = .2, bool ui = false) {
        g.begin(0, {100, 100}, 0, ui);
        return g.end(0, p, t);
    };
    check(swipe({40, 105}) == Command::Left, "left swipe");
    check(swipe({100, 40}) == Command::Faster, "up swipe");
    check(swipe({100, 160}) == Command::Slower, "down swipe");
    check(!swipe({105, 105}), "tiny ignored");
    check(!swipe({160, 160}), "ambiguous ignored");
    check(!swipe({160, 100}, 1), "long ignored");
    check(!swipe({160, 100}, .2, true), "UI ignored");
    g.begin(1, {100, 100}, 0, false);
    check(!g.end(1, {160, 100}, .2), "extra finger ignored");
    g.begin(0, {100, 100}, 0, false);
    g.begin(1, {0, 0}, 0, false);
    check(!g.end(1, {200, 0}, .2), "extra end ignored");
    check(g.end(0, {160, 100}, .2) == Command::Right, "primary retained");
    g.begin(0, {100, 100}, 0, false);
    g.clear();
    check(!g.end(0, {160, 100}, .2), "cancellation");
    auto vp = Viewport::fit(1200, 800);
    auto p = vp.world({600, 400});
    check(p && p->x == 240 && p->y == 400, "letterbox conversion");
    check(!vp.world({10, 400}), "bars excluded");
}
void spawning() {
    double worstGap = 0;
    int collections = 0, planets = 0, planets2 = 0;
    for (unsigned seed = 1; seed <= 16; ++seed) {
        Model m({}, seed);
        launch(m);
        for (int tick = 0; tick < 7200; ++tick) {
            if (m.state() == State::Playing) {
                // Follow the nearest upcoming planet with the actual bounded heading model.
                const Object *target = nullptr;
                for (const auto &o : m.run().objects)
                    if (isPlanet(o.kind) && o.position.y < m.config().shipY &&
                        (!target || o.position.y > target->position.y))
                        target = &o;
                int desired = 0;
                if (target && std::abs(target->position.x - 240) > 5)
                    desired = target->position.x < 240 ? -1 : 1;
                while (m.run().heading < desired)
                    m.command(Command::Right);
                while (m.run().heading > desired)
                    m.command(Command::Left);
                if (seed % 2 == 0)
                    m.command(Command::Faster);
                else
                    m.command(Command::Slower);
            }
            if (m.state() == State::GameOver)
                m.command(Command::Play);
            const double before = m.run().fuel;
            m.update(1.0 / 60);
            if (m.state() == State::Playing && m.run().fuel > before)
                ++collections;
            for (const auto &o : m.run().objects) {
                if (std::abs(o.position.y + o.radius) < 1e-9) {
                    if (o.kind == Kind::Planet)
                        ++planets;
                    if (o.kind == Kind::Planet2)
                        ++planets2;
                }
            }
            worstGap = std::max(worstGap, m.run().fuelGap);
            check(m.run().objects.size() <= m.config().maxObjects, "spawn population bounded");
            for (const auto &o : m.run().objects)
                check(o.position.y < 830, "expired objects removed");
        }
    }
    std::cout << "16 steering seeds: fuel collections=" << collections
              << ", maximum opportunity gap=" << worstGap << " seconds\n";
    check(collections > 20, "scripted steering can collect offered fuel");
    check(worstGap <= 4.0 + 1.0 / 60 + 1e-6, "fuel opportunity deadline across steering seeds");
    std::cout << "Fuel spawns: planet=" << planets << ", planet2=" << planets2 << "\n";
    check(planets2 > planets && planets2 < planets * 1.6, "planet 2 is slightly more common");
    Model left;
    launch(left);
    left.addObject({Kind::Planet, {200, 200}, 10, 24, false});
    left.command(Command::Left);
    left.update(1.0 / 60);
    check(left.run().objects.front().position.x > 200, "left input moves world right");
}
void planetVariants() {
    for (const auto kind : {Kind::Planet, Kind::Planet2}) {
        Config cfg;
        cfg.minDrain = 30;
        cfg.maxFuelGap = 1;
        Model m(cfg, 99);
        launch(m);
        steps(m, 60);
        const double before = m.run().fuel;
        m.addObject(contact(m, kind));
        m.update(cfg.step);
        const double reward = kind == Kind::Planet2 ? 10 : 25;
        check(std::abs(m.run().fuel - (before - 30 * cfg.step + reward)) < 1e-8,
              "each planet grants its own fuel reward");
        check(m.notice() == (kind == Kind::Planet2 ? "+10 fuel" : "+25 fuel"),
              "pickup feedback matches actual planet reward");
        const auto after = m.run().fuel;
        m.update(cfg.step);
        check(m.run().fuel < after, "both planet variants are single-use");
    }
    Model capped;
    launch(capped);
    capped.addObject(contact(capped, Kind::Planet2));
    capped.update(1.0 / 60);
    check(capped.run().fuel == 100, "planet 2 respects maximum fuel");
    for (const double share : {0.0, 1.0}) {
        Config cfg;
        cfg.planet2Share = share;
        cfg.fuelSpawnChance = 1;
        cfg.spawnBase = 1;
        cfg.minSpawn = .2;
        Model m(cfg);
        launch(m);
        steps(m, 30);
        check(!m.run().objects.empty(), "configured fuel spawns exist");
        for (const auto &o : m.run().objects)
            check(o.kind == (share == 1 ? Kind::Planet2 : Kind::Planet),
                  "planet variant weight endpoints are honored");
    }
    Config bad;
    bad.planet2Share = 1.1;
    bool rejected = false;
    try {
        Model invalid(bad);
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    check(rejected, "out-of-range pickup probabilities rejected");
}
void persistence() {
    auto directory = std::filesystem::temp_directory_path() / "space-cruise-regression";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    auto path = directory / "save";
    Store store(path);
    std::string error;
    check(store.load() == Save{}, "missing defaults");
    check(store.write({120, false, false}, error), "write save");
    check(store.load() == Save{120, false, false}, "save round trip");
    std::filesystem::create_directory(path.string() + ".tmp");
    check(!store.write({999, true, true}, error) && store.load() == Save{120, false, false},
          "failed temporary write preserves valid primary");
    std::filesystem::remove(path.string() + ".tmp");
    check(store.write({230, true, false}, error), "atomic replacement");
    {
        std::ofstream out(path);
        out << "broken";
    }
    check(store.load() == Save{120, false, false}, "corrupt primary backup recovery");
    {
        std::ofstream out(path.string() + ".bak");
        out << "SPACECRUISE 99\n500 1 1\n";
    }
    check(store.load() == Save{}, "unknown schema defaults");
    {
        std::ofstream out(path);
        out << "SPACECRUISE 1\n-1 1 1\n";
    }
    check(store.load() == Save{}, "negative score rejected");
    {
        std::ofstream out(path);
        out << "SPACECRUISE 1\n9999999999999999999999 1 1\n";
    }
    check(store.load() == Save{}, "oversized score rejected");
    auto blocked = directory / "file";
    {
        std::ofstream out(blocked);
        out << "x";
    }
    check(!Store(blocked / "save").write({10, true, true}, error) && !error.empty(),
          "save failure nonfatal");
    std::filesystem::remove_all(directory);
}
void soak() {
    Model m({}, 20261127);
    launch(m);
    int resets = 0;
    for (int i = 0; i < 108000; ++i) {
        if (m.state() == State::Playing && i % 90 == 0)
            m.command(i % 180 == 0 ? Command::Left : Command::Right);
        if (m.state() == State::GameOver) {
            m.command(Command::Play);
            ++resets;
        }
        m.update(1. / 60);
        check(m.run().objects.size() <= m.config().maxObjects, "objects bounded");
        check(m.run().stars.size() == 100, "stars fixed");
    }
    for (int i = 0; i < 25; ++i) {
        m.command(Command::Menu);
        m.command(Command::Play);
        steps(m, 180);
        check(m.run().stars.size() == 100 && m.run().score == 0 && m.run().lives == 3,
              "25 replay resets");
    }
    std::cout << "1800 simulated seconds, " << resets
              << " natural replays plus 25 forced replays\n";
}
} // namespace
int main(int argc, char **) {
    try {
        if (argc > 1)
            soak();
        else {
            damageReset();
            rules();
            timing();
            deterministic();
            gestures();
            spawning();
            planetVariants();
            persistence();
        }
        std::cout << checks << " checks passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n';
        return 1;
    }
}
