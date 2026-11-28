#include "resourcemanager.hpp"
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
sf::Texture &ResourceManager::getTexture(const std::string &name) {
    if (auto it = textures_.find(name); it != textures_.end())
        return it->second;
    sf::Texture texture;
    if (!texture.loadFromFile(path(name)))
        throw std::runtime_error("Missing asset: " + path(name).string());
    texture.setSmooth(true);
    return textures_.emplace(name, std::move(texture)).first->second;
}
std::filesystem::path assetRoot() {
#ifdef __ANDROID__
    return ""; // SFML opens packaged assets through AAssetManager.
#elif defined(_WIN32)
    std::wstring buffer(32768, L'\0');
    const auto n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (n == 0 || n >= buffer.size())
        throw std::runtime_error("Cannot resolve executable assets");
    buffer.resize(n);
    return std::filesystem::path(buffer).parent_path() / "static";
#else
    return std::filesystem::read_symlink("/proc/self/exe").parent_path() / "static";
#endif
}
