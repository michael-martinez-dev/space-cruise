#include <SFML/Graphics.hpp>
#include <SFML/Main.hpp>
#include <iostream>
int main() {
    sf::RenderWindow window(sf::VideoMode({480, 800}), "Space Cruise Android Probe");
    sf::Texture texture;
    if (!texture.loadFromFile("icons/rocketship.png"))
        return 2;
    sf::Sprite sprite(texture);
    sprite.setPosition({200, 400});
    window.setFramerateLimit(60);
    bool paused = false;
    while (window.isOpen()) {
        while (auto e = window.pollEvent()) {
            if (e->is<sf::Event::Closed>())
                window.close();
            if (e->is<sf::Event::FocusLost>()) {
                paused = true;
                std::clog << "PROBE background\n";
            }
            if (e->is<sf::Event::FocusGained>())
                std::clog << "PROBE returned: touch to resume\n";
            if (auto *t = e->getIf<sf::Event::TouchBegan>()) {
                sprite.setPosition(sf::Vector2f(t->position));
                paused = false;
                std::clog << "PROBE touch " << t->finger << '\n';
            }
        }
        window.clear(paused ? sf::Color(80, 30, 30) : sf::Color(10, 20, 40));
        window.draw(sprite);
        window.display();
    }
}
