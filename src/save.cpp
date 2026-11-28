#include "cruise/save.hpp"
#include <cstdlib>
#include <fstream>
#include <optional>
#include <sstream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#ifdef __ANDROID__
#include <SFML/System/NativeActivity.hpp>
#include <android/native_activity.h>
#endif
namespace cruise {
namespace {
std::optional<Save> read(const std::filesystem::path &path) {
    std::ifstream file(path);
    if (!file)
        return {};
    // Bound file parsing; don't allocate based on untrusted save lengths.
    std::string data;
    char c;
    while (file.get(c)) {
        if (data.size() >= 128)
            return {};
        data += c;
    }
    std::istringstream in(data);
    std::string magic, best;
    int version{}, shake{}, hint{};
    if (!(in >> magic >> version >> best >> shake >> hint) || magic != "SPACECRUISE" ||
        version != 1 || (shake != 0 && shake != 1) || (hint != 0 && hint != 1) || best.empty() ||
        best.size() > 16)
        return {};
    std::uint64_t score = 0;
    for (char digit : best) {
        if (digit < '0' || digit > '9')
            return {};
        score = score * 10 + static_cast<unsigned>(digit - '0');
    }
    if (score > 1000000000000000ULL)
        return {};
    in >> std::ws;
    if (!in.eof())
        return {};
    return Save{score, shake != 0, hint != 0};
}
bool replace(const std::filesystem::path &from, const std::filesystem::path &to) {
#ifdef _WIN32
    return MoveFileExW(from.c_str(), to.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    return !ec;
#endif
}
} // namespace
Save Store::load() const {
    if (auto s = read(path_))
        return *s;
    if (auto s = read(path_.string() + ".bak"))
        return *s;
    return {};
}
bool Store::write(const Save &save, std::string &error) const noexcept {
    try {
        if (save.best > 1000000000000000ULL)
            throw std::runtime_error("Score exceeds save bounds");
        if (!path_.parent_path().empty())
            std::filesystem::create_directories(path_.parent_path());
        const auto temp = path_.string() + ".tmp", backup = path_.string() + ".bak";
        {
            std::ofstream out(temp, std::ios::trunc);
            out << "SPACECRUISE 1\n" << save.best << ' ' << save.shake << ' ' << save.hint << '\n';
            out.flush();
            if (!out)
                throw std::runtime_error("Cannot write save temporary file");
        }
        if (!read(temp))
            throw std::runtime_error("Save readback failed");
        // Back up only a known valid primary; retain good backup after corrupt saves.
        if (read(path_)) {
            const auto bt = backup + ".tmp";
            std::filesystem::copy_file(path_, bt,
                                       std::filesystem::copy_options::overwrite_existing);
            if (!replace(bt, backup))
                throw std::runtime_error("Cannot preserve previous save");
        }
        if (!replace(temp, path_))
            throw std::runtime_error("Cannot replace save");
        error.clear();
        return true;
    } catch (const std::exception &e) {
        error = e.what();
        return false;
    }
}
std::filesystem::path savePath() {
#ifdef __ANDROID__
    return std::filesystem::path(sf::getNativeActivity()->internalDataPath) / "space-cruise.save";
#elif defined(_WIN32)
    if (auto *p = std::getenv("LOCALAPPDATA"))
        return std::filesystem::path(p) / "SpaceCruise" / "save.txt";
#else
    if (auto *p = std::getenv("XDG_DATA_HOME"))
        return std::filesystem::path(p) / "space-cruise" / "save.txt";
    if (auto *p = std::getenv("HOME"))
        return std::filesystem::path(p) / ".local/share/space-cruise/save.txt";
#endif
    // Report failed saving rather than silently writing inside packaged assets.
    return std::filesystem::path("/unavailable-space-cruise-storage/save.txt");
}
} // namespace cruise
