#pragma once
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <map>
#include <string>
class ResourceManager {
    std::filesystem::path root_;
    std::map<std::string, sf::Texture> textures_;

  public:
    explicit ResourceManager(std::filesystem::path root) : root_(std::move(root)) {}
    sf::Texture &getTexture(const std::string &name);
    std::filesystem::path path(const std::string &name) const {
        return root_ / name;
    }
};
std::filesystem::path assetRoot();
