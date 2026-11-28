#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace cruise {
struct Save {
    std::uint64_t best{};
    bool shake = true, hint = true;
    bool operator==(const Save &) const = default;
};
class Store {
    std::filesystem::path path_;

  public:
    explicit Store(std::filesystem::path path) : path_(std::move(path)) {}
    Save load() const;
    // False means the application should show a nonblocking warning.
    bool write(const Save &save, std::string &error) const noexcept;
};
std::filesystem::path savePath();
} // namespace cruise
