#include "logging/explosion_suspect.h"

#include <cmath>

namespace basic_protect {

std::optional<Suspect> nearestPlayer(const std::vector<PlayerPoint> &players, Dimension dimension, double x, double y,
                                     double z, int radius)
{
    const PlayerPoint *best = nullptr;
    double best_squared = static_cast<double>(radius) * static_cast<double>(radius);
    for (const PlayerPoint &player : players) {
        if (player.dimension != dimension) {
            continue;
        }
        const double dx = player.x - x;
        const double dy = player.y - y;
        const double dz = player.z - z;
        const double squared = dx * dx + dy * dy + dz * dz;
        if (squared < best_squared || (best == nullptr && squared <= best_squared)) {
            best = &player;
            best_squared = squared;
        }
    }
    if (best == nullptr) {
        return std::nullopt;
    }
    return Suspect{best->name, static_cast<int>(std::lround(std::sqrt(best_squared)))};
}

} // namespace basic_protect
