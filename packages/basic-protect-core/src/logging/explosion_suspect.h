/// @file explosion_suspect.h
/// The experimental guess at who caused an explosion: the nearest player at that moment. It is a hint and not proof,
/// which is why it is stored beside the record and never as the actor.

#pragma once

#include "logging/chunk_key.h"

#include <optional>
#include <string>
#include <vector>

namespace basic_protect {

struct PlayerPoint {
    std::string name;
    Dimension dimension = Dimension::Overworld;
    double x = 0;
    double y = 0;
    double z = 0;
};

struct Suspect {
    std::string name;
    int distance = 0; ///< blocks, rounded
};

/// The closest player in the same dimension within `radius` blocks (straight-line distance, inclusive), or nothing.
/// On a tie the earlier one in the list wins.
[[nodiscard]] std::optional<Suspect> nearestPlayer(const std::vector<PlayerPoint> &players, Dimension dimension,
                                                   double x, double y, double z, int radius);

} // namespace basic_protect
