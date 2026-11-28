#pragma once
#include "cruise/input.hpp"
#include "cruise/model.hpp"
#include "cruise/save.hpp"
#include "resourcemanager.hpp"
#include <SFML/Graphics.hpp>
#include <optional>
struct LaunchOptions {
    unsigned seed = 1;
    bool smoke = false;
    std::filesystem::path screenshots;
    std::optional<std::filesystem::path> save;
};
class Game {
    struct Button {
        std::string label;
        sf::FloatRect bounds;
        cruise::Command action;
        bool setting = false;
    };
    LaunchOptions options_;
    cruise::Model model_;
    cruise::Clock simulation_;
    cruise::Gesture gesture_;
    cruise::Store store_;
    cruise::Save save_;
    ResourceManager assets_;
    sf::Font font_;
    sf::RenderWindow window_;
    sf::Clock frame_, uptime_;
    std::vector<Button> buttons_;
    std::optional<std::size_t> pressed_;
    std::string saveError_;
    double visualTime_{};
    float density_ = 1;
    bool focused_ = true;
    void checkpoint();
    void send(cruise::Command command);
    void events();
    void layout();
    void draw();
    void text(const std::string &label, float x, float y, unsigned size,
              sf::Color color = sf::Color::White, bool centered = false);
    void box(sf::FloatRect rect, sf::Color color);
    std::optional<std::size_t> hit(cruise::Vec pixel) const;
    std::optional<cruise::Vec> world(cruise::Vec pixel) const;
    void press(cruise::Vec pixel);
    void release(cruise::Vec pixel);
    void sprite(const std::string &asset, cruise::Vec position, float diameter, float rotation = 0);

  public:
    explicit Game(LaunchOptions options = {});
    int run();
};
