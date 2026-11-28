#include "cruise/input.hpp"
#include <stdexcept>
namespace cruise {
Gesture::Gesture(GestureConfig cfg) : cfg_(cfg) {
    if (!std::isfinite(cfg.distance) || !std::isfinite(cfg.dominance) ||
        !std::isfinite(cfg.maxSeconds) || cfg.distance <= 0 || cfg.dominance <= 1 ||
        cfg.maxSeconds <= 0)
        throw std::invalid_argument("Invalid gestures");
}
void Gesture::begin(unsigned finger, Vec dp, double time, bool onUI) {
    // Ignore extra fingers; they cannot replace the tracked primary gesture.
    if (finger != 0 || start_)
        return;
    if (onUI) {
        clear();
        return;
    }
    if (!std::isfinite(dp.x) || !std::isfinite(dp.y) || !std::isfinite(time))
        return;
    start_ = dp;
    time_ = time;
    finger_ = finger;
}
std::optional<Command> Gesture::end(unsigned finger, Vec dp, double time) {
    if (!start_ || finger != finger_)
        return {};
    const auto from = *start_;
    clear();
    const auto elapsed = time - time_, dx = dp.x - from.x, dy = dp.y - from.y;
    if (!std::isfinite(elapsed) || !std::isfinite(dx) || !std::isfinite(dy) || elapsed < 0 ||
        elapsed > cfg_.maxSeconds)
        return {};
    const double x = std::abs(dx), y = std::abs(dy);
    if (std::max(x, y) < cfg_.distance)
        return {};
    if (x >= y * cfg_.dominance)
        return dx < 0 ? Command::Left : Command::Right;
    if (y >= x * cfg_.dominance)
        return dy < 0 ? Command::Faster : Command::Slower;
    return {};
}
Viewport Viewport::fit(double sw, double sh, double ww, double wh) {
    if (sw <= 0 || sh <= 0 || ww <= 0 || wh <= 0)
        return {};
    const auto scale = std::min(sw / ww, sh / wh);
    return {(sw - ww * scale) / 2, (sh - wh * scale) / 2, ww * scale, wh * scale};
}
std::optional<Vec> Viewport::world(Vec p, double ww, double wh) const {
    if (width <= 0 || height <= 0 || p.x < left || p.y < top || p.x > left + width ||
        p.y > top + height)
        return {};
    return Vec{(p.x - left) * ww / width, (p.y - top) * wh / height};
}
} // namespace cruise
