#include "game.hpp"
#include <SFML/Main.hpp>
#include <iostream>
#include <random>
int main(int argc, char **argv) {
    try {
        LaunchOptions options;
        options.seed = std::random_device{}();
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--smoke")
                options.smoke = true;
            else if (arg == "--seed" && i + 1 < argc)
                options.seed = static_cast<unsigned>(std::stoul(argv[++i]));
            else if (arg == "--screenshots" && i + 1 < argc)
                options.screenshots = argv[++i];
            else if (arg == "--save" && i + 1 < argc)
                options.save = argv[++i];
            else
                throw std::runtime_error(
                    "Usage: space-cruise [--seed N] [--smoke] [--screenshots DIR] [--save FILE]");
        }
        std::clog << "Space Cruise 0.2.0-rc1 seed=" << options.seed << '\n';
        return Game(options).run();
    } catch (const std::exception &e) {
        std::cerr << "Space Cruise: " << e.what() << '\n';
        return 1;
    }
}
