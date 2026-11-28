#pragma once
#include "model.hpp"
#include <limits>
#include <optional>
namespace cruise {
// Reserved by the pinned SFML Android backend patch; never a real pointer ID.
inline constexpr unsigned CancelledTouch = std::numeric_limits<unsigned>::max();
struct GestureConfig {
    double distance = 32, dominance = 1.35, maxSeconds = .7;
};
class Gesture {
    GestureConfig cfg_;
    std::optional<Vec> start_;
    double time_{};
    unsigned finger_{};

  public:
    explicit Gesture(GestureConfig cfg = {});
    void clear() {
        start_.reset();
    }
    void begin(unsigned finger, Vec dp, double time, bool onUI);
    std::optional<Command> end(unsigned finger, Vec dp, double time);
};
struct Viewport {
    double left{}, top{}, width{}, height{};
    static Viewport fit(double screenW, double screenH, double worldW = 480, double worldH = 800);
    std::optional<Vec> world(Vec pixel, double worldW = 480, double worldH = 800) const;
};
} // namespace cruise
