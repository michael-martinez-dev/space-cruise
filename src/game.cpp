#include "game.hpp"
#include <cmath>
#include <iostream>
#ifdef __ANDROID__
#include <SFML/System/NativeActivity.hpp>
#include <android/configuration.h>
#include <android/native_activity.h>
#endif
using namespace cruise;
namespace {
const sf::Color ink(0, 0, 0), panel(18, 30, 51), muted(153, 176, 201), blue(91, 185, 232),
    purple(185, 146, 247);
}
Game::Game(LaunchOptions options)
    : options_(std::move(options)), model_({}, options_.seed),
      store_(options_.save.value_or(savePath())), save_(store_.load()), assets_(assetRoot()),
      window_(sf::VideoMode({480, 800}), "Space Cruise") {
    if (!font_.openFromFile(assets_.path("fonts/roboto_mono/static/RobotoMono-Medium.ttf")))
        throw std::runtime_error("Font asset unavailable");
    for (auto name : {"rocketship", "explosion", "planet_medium", "planet2_medium", "asteroid"})
        assets_.getTexture(std::string("icons/") + name + ".png");
    window_.setKeyRepeatEnabled(false);
    window_.setFramerateLimit(60);
#ifdef __ANDROID__
    auto *configuration = AConfiguration_new();
    AConfiguration_fromAssetManager(configuration, sf::getNativeActivity()->assetManager);
    int d = AConfiguration_getDensity(configuration);
    if (d > 0 && d < 1000)
        density_ = static_cast<float>(d) / 160.f;
    AConfiguration_delete(configuration);
#endif
    layout();
}
void Game::checkpoint() {
    save_.best = std::max(save_.best, model_.run().points());
    if (!store_.write(save_, saveError_))
        std::clog << "Save warning: " << saveError_ << '\n';
}
void Game::send(Command c) {
    const auto before = model_.state();
    if (c == Command::Menu || c == Command::Restart || c == Command::Quit)
        checkpoint();
    model_.command(c);
    if (model_.state() != before) {
        gesture_.clear();
        pressed_.reset();
        simulation_.reset();
        (void)frame_.restart();
        layout();
    }
}
std::optional<Vec> Game::world(Vec pixel) const {
    const auto s = window_.getSize();
    return Viewport::fit(s.x, s.y).world(pixel);
}
std::optional<std::size_t> Game::hit(Vec pixel) const {
    auto p = world(pixel);
    if (!p)
        return {};
    for (std::size_t i = 0; i < buttons_.size(); ++i)
        if (buttons_[i].bounds.contains({static_cast<float>(p->x), static_cast<float>(p->y)}))
            return i;
    return {};
}
void Game::press(Vec p) {
    pressed_ = hit(p);
}
void Game::release(Vec p) {
    auto target = hit(p);
    if (target && target == pressed_) {
        const auto button = buttons_[*target];
        pressed_.reset();
        if (button.setting) {
            save_.shake = !save_.shake;
            checkpoint();
            layout();
        } else
            send(button.action);
    }
    pressed_.reset();
}
void Game::events() {
    while (auto e = window_.pollEvent()) {
        if (e->is<sf::Event::Closed>()) {
            send(Command::Quit);
            return;
        }
        if (e->is<sf::Event::Resized>()) {
            gesture_.clear();
            pressed_.reset();
            layout();
        }
        if (e->is<sf::Event::FocusLost>()) {
            focused_ = false;
            model_.background();
            gesture_.clear();
            pressed_.reset();
            checkpoint();
            simulation_.reset();
            (void)frame_.restart();
            layout();
        }
        if (e->is<sf::Event::FocusGained>()) {
            focused_ = true;
            (void)frame_.restart();
            simulation_.reset();
        }
        if (auto *touch = e->getIf<sf::Event::TouchEnded>();
            touch && touch->finger == CancelledTouch) {
            gesture_.clear();
            pressed_.reset();
            continue;
        }
        if (!focused_)
            continue;
        if (auto *k = e->getIf<sf::Event::KeyPressed>()) {
            using K = sf::Keyboard::Key;
            if (k->code == K::Left)
                send(Command::Left);
            if (k->code == K::Right)
                send(Command::Right);
            if (k->code == K::Up)
                send(Command::Faster);
            if (k->code == K::Down)
                send(Command::Slower);
            if (k->code == K::Space)
                send(model_.state() == State::Paused ? Command::Resume : Command::Pause);
            if (k->code == K::Escape)
                send(Command::Back);
            if (k->code == K::Enter)
                send(model_.state() == State::Paused ? Command::Resume : Command::Play);
            if (k->code == K::R)
                send(Command::Restart);
            if (k->code == K::M)
                send(Command::Menu);
        }
        if (auto *t = e->getIf<sf::Event::TouchBegan>(); t && t->finger == 0) {
            Vec p{static_cast<double>(t->position.x), static_cast<double>(t->position.y)};
            press(p);
            gesture_.begin(t->finger, {p.x / density_, p.y / density_},
                           uptime_.getElapsedTime().asSeconds(), hit(p).has_value() || !world(p));
        }
        if (auto *t = e->getIf<sf::Event::TouchEnded>(); t && t->finger == 0) {
            Vec p{static_cast<double>(t->position.x), static_cast<double>(t->position.y)};
            const auto action = gesture_.end(t->finger, {p.x / density_, p.y / density_},
                                             uptime_.getElapsedTime().asSeconds());
            if (action)
                send(*action);
            else
                release(p);
        }
#ifndef __ANDROID__
        if (auto *m = e->getIf<sf::Event::MouseButtonPressed>();
            m && m->button == sf::Mouse::Button::Left)
            press({double(m->position.x), double(m->position.y)});
        if (auto *m = e->getIf<sf::Event::MouseButtonReleased>();
            m && m->button == sf::Mouse::Button::Left)
            release({double(m->position.x), double(m->position.y)});
#endif
    }
}
void Game::layout() {
    const auto s = window_.getSize();
    if (s.x == 0 || s.y == 0)
        return;
    const auto vp = Viewport::fit(s.x, s.y);
    sf::View view(sf::FloatRect({0, 0}, {480, 800}));
    view.setViewport(sf::FloatRect({float(vp.left / s.x), float(vp.top / s.y)},
                                   {float(vp.width / s.x), float(vp.height / s.y)}));
    window_.setView(view);
    buttons_.clear();
    auto button = [&](std::string label, float y, Command c, bool setting = false) {
        buttons_.push_back({std::move(label), {{60, y}, {360, 56}}, c, setting});
    };
    switch (model_.state()) {
    case State::Title:
        button("PLAY", 332, Command::Play);
        button("BEST SCORE", 404, Command::BestScore);
        button("SETTINGS", 476, Command::Settings);
        button("CREDITS", 548, Command::Credits);
        break;
    case State::Paused:
        button("RESUME", 332, Command::Resume);
        button("RESTART", 404, Command::Restart);
        button("MAIN MENU", 476, Command::Menu);
        break;
    case State::GameOver:
        button("REPLAY", 428, Command::Play);
        button("MAIN MENU", 500, Command::Menu);
        break;
    case State::Settings:
        button(save_.shake ? "SHAKE: ON" : "SHAKE: OFF", 350, Command::Settings, true);
        button("BACK", 500, Command::Back);
        break;
    case State::BestScore:
    case State::Credits:
        button("BACK", 600, Command::Back);
        break;
    case State::Playing:
    case State::Countdown:
    case State::Dying:
        buttons_.push_back({"II", {{380, 32}, {68, 56}}, Command::Pause, false});
        break;
    default:
        break;
    }
}
void Game::text(const std::string &label, float x, float y, unsigned size, sf::Color color,
                bool center) {
    sf::Text t(font_, label, size);
    t.setFillColor(color);
    if (center) {
        auto b = t.getLocalBounds();
        t.setOrigin({b.position.x + b.size.x / 2, 0});
    }
    t.setPosition({x, y});
    window_.draw(t);
}
void Game::box(sf::FloatRect rect, sf::Color color) {
    sf::RectangleShape shape(rect.size);
    shape.setPosition(rect.position);
    shape.setFillColor(color);
    window_.draw(shape);
}
void Game::sprite(const std::string &asset, Vec p, float diameter, float rotation) {
    auto &texture = assets_.getTexture("icons/" + asset + ".png");
    sf::Sprite image(texture);
    auto size = texture.getSize();
    image.setOrigin({float(size.x) / 2, float(size.y) / 2});
    const float scale = diameter / float(std::max(size.x, size.y));
    image.setScale({scale, scale});
    image.setPosition({float(p.x), float(p.y)});
    image.setRotation(sf::degrees(rotation));
    window_.draw(image);
}
void Game::draw() {
    window_.clear(ink);
    const auto &r = model_.run();
    const auto state = model_.state();
    for (const auto &star : r.stars) {
        sf::CircleShape dot(float(1.5 / star.depth));
        dot.setPosition({float(star.position.x), float(star.position.y)});
        dot.setFillColor(muted);
        window_.draw(dot);
    }
    bool inRun = state == State::Playing || state == State::Countdown || state == State::Paused ||
                 state == State::Dying;
    if (inRun) {
        for (const auto &o : r.objects)
            sprite(o.kind == Kind::Planet    ? "planet_medium"
                   : o.kind == Kind::Planet2 ? "planet2_medium"
                                             : "asteroid",
                   o.position, float(o.radius * 2));
        double shake = save_.shake && state == State::Playing
                           ? std::sin(visualTime_ * 57) * r.speed() * .12
                           : 0;
        sprite(state == State::Dying ? "explosion" : "rocketship", {240 + shake, 640},
               state == State::Dying ? 96.f : 48.f, float(r.heading * 45));
        box({{20, 24}, {440, 116}}, sf::Color(18, 30, 51, 235));
        text("HIGH SCORE " + std::to_string(save_.best > r.points() ? save_.best : r.points()), 36, 14, 10, purple);
        text("SCORE " + std::to_string(r.points()), 36, 34, 22);
        text("LIVES " + std::to_string(r.lives), 36, 68, 17, muted);
        text("SPEED " + std::to_string(r.speed()) + " / MIN " + std::to_string(r.floor), 36, 102,
             17, blue);
        box({{220, 76}, {138, 10}}, sf::Color(50, 66, 85));
        box({{220, 76}, {float(138 * r.fuel / 100), 10}}, r.fuel < 20 ? purple : blue);
        text((r.fuel < 20 ? "LOW FUEL " : "FUEL ") + std::to_string(int(std::ceil(r.fuel))), 220,
             98, 15, r.fuel < 20 ? purple : muted);
        if (!model_.notice().empty() && state != State::Dying)
            text(model_.notice(), 240, 710, 18, purple, true);
        if (state == State::Countdown) {
            text(std::to_string(int(std::ceil(model_.timer()))), 240, 300, 72, blue, true);
            text("READY FOR LAUNCH", 240, 400, 22, muted, true);
        }
        if (state == State::Dying)
            text("SHIP LOST", 240, 340, 30, purple, true);
        if (save_.hint && (state == State::Countdown || state == State::Playing)) {
            text("LEFT / RIGHT: STEER", 240, 174, 16, muted, true);
            text("UP / DOWN: SPEED", 240, 198, 16, muted, true);
            text("Arrow keys or one-thumb swipes", 240, 222, 13, muted, true);
        }
    }
    if (!inRun || state == State::Paused) {
        if (state == State::Paused)
            box({{0, 0}, {480, 800}}, sf::Color(8, 14, 29, 240));
        text("S P A C E  C R U I S E", 240, 70, 22, blue, true);
        switch (state) {
        case State::Title:
            text("KEEP GOING.", 240, 136, 36, sf::Color::White, true);
            text("Find fuel. Dodge rock. Push faster.", 240, 195, 15, muted, true);
            sprite("rocketship", {240, 270}, 56);
            text("BEST  " + std::to_string(save_.best), 240, 650, 20, purple, true);
            break;
        case State::Paused:
            text("PAUSED", 240, 210, 38, sf::Color::White, true);
            text("Your run is right where you left it.", 240, 275, 14, muted, true);
            break;
        case State::GameOver:
            text("END OF FLIGHT", 240, 200, 32, sf::Color::White, true);
            text("SCORE  " + std::to_string(r.points()), 240, 280, 24, blue, true);
            text("BEST   " + std::to_string(save_.best), 240, 326, 24, purple, true);
            break;
        case State::BestScore:
            text("PERSONAL BEST", 240, 200, 30, sf::Color::White, true);
            text(std::to_string(save_.best), 240, 300, 64, purple, true);
            break;
        case State::Settings:
            text("SETTINGS", 240, 200, 34, sf::Color::White, true);
            text("Turn shake off for reduced motion.", 240, 280, 15, muted, true);
            break;
        case State::Credits:
            text("CREDITS", 240, 180, 34, sf::Color::White, true);
            text("Michael Martinez", 240, 270, 22, sf::Color::White, true);
            text("Built with C++20 and SFML 3.1", 240, 325, 15, muted, true);
            text("Art: Icons8 (original project)", 240, 365, 15, muted, true);
            text("Roboto Mono: Google / OFL 1.1", 240, 405, 15, muted, true);
            text("See bundled notices for licenses.", 240, 450, 14, muted, true);
            break;
        default:
            break;
        }
    }
    for (const auto &b : buttons_) {
        box(b.bounds, panel);
        box({b.bounds.position, {3, b.bounds.size.y}}, blue);
        text(b.label, b.bounds.position.x + b.bounds.size.x / 2, b.bounds.position.y + 14, 21,
             sf::Color::White, true);
    }
    if (!saveError_.empty())
        text("Save unavailable - run can continue", 240, 750, 13, purple, true);
    window_.display();
}
int Game::run() {
    unsigned frames = 0;
    while (window_.isOpen() && model_.state() != State::Exit) {
        events();
        if (model_.state() == State::Exit)
            break;
        auto before = model_.state();
        const double dt = options_.smoke ? 1.0 / 60 : frame_.restart().asSeconds();
        if (options_.smoke) {
            if (frames == 45)
                send(Command::Play);
            if (frames == 245)
                for (int i = 0; i < 30; ++i)
                    send(Command::Faster);
            if (frames == 460)
                send(Command::Pause);
            if (frames == 490)
                send(Command::Resume);
            if (frames == 520 && model_.state() == State::Playing)
                model_.addObject({Kind::Asteroid, {240, 640}, 1, 20, false});
            if (frames == 640)
                send(Command::Menu);
            if (frames == 660)
                send(Command::Settings);
            if (frames == 700)
                send(Command::Back);
            if (frames == 720)
                send(Command::Quit);
        }
        if (focused_)
            simulation_.advance(dt, model_.config(), [&](double step) {
                auto state = model_.state();
                model_.update(step);
                return state == model_.state();
            });
        if (model_.state() != before) {
            simulation_.reset();
            (void)frame_.restart();
            layout();
            if (model_.state() == State::GameOver)
                checkpoint();
        }
        if (model_.state() == State::Playing && model_.run().score > 20 && save_.hint) {
            save_.hint = false;
            checkpoint();
        }
        visualTime_ += std::min(dt, .25);
        draw();
        if (options_.smoke && !options_.screenshots.empty() &&
            (frames == 30 || frames == 240 || frames == 420 || frames == 475 || frames == 525 ||
             frames == 600 || frames == 680)) {
            std::filesystem::create_directories(options_.screenshots);
            sf::Texture capture(window_.getSize());
            capture.update(window_);
            if (!capture.copyToImage().saveToFile(options_.screenshots /
                                                  ("frame-" + std::to_string(frames) + ".png")))
                return 3;
        }
        ++frames;
    }
    checkpoint();
    window_.close();
    return 0;
}
