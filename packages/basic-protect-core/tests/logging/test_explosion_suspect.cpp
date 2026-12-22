#include "logging/explosion_suspect.h"
#include "test_framework.h"

using basic_protect::Dimension;
using basic_protect::nearestPlayer;
using basic_protect::PlayerPoint;

TEST(nearestPlayerInRangeWins)
{
    const std::vector<PlayerPoint> players{{"Far", Dimension::Overworld, 20, 64, 0},
                                           {"Near", Dimension::Overworld, 3, 64, 4}};
    const auto suspect = nearestPlayer(players, Dimension::Overworld, 0, 64, 0, 32);
    CHECK(suspect.has_value());
    CHECK_EQ(suspect->name, std::string("Near"));
    CHECK_EQ(suspect->distance, 5);
}

TEST(playersTooFarOrElsewhereAreNotSuspects)
{
    const std::vector<PlayerPoint> players{{"Far", Dimension::Overworld, 100, 64, 0},
                                           {"OtherWorld", Dimension::Nether, 0, 64, 0}};
    CHECK(!nearestPlayer(players, Dimension::Overworld, 0, 64, 0, 32).has_value());
    CHECK(!nearestPlayer({}, Dimension::Overworld, 0, 64, 0, 32).has_value());
}

TEST(theRadiusIsInclusiveAndTiesKeepTheFirst)
{
    const std::vector<PlayerPoint> players{{"A", Dimension::End, 8, 0, 0}, {"B", Dimension::End, -8, 0, 0}};
    const auto suspect = nearestPlayer(players, Dimension::End, 0, 0, 0, 8);
    CHECK(suspect.has_value());
    CHECK_EQ(suspect->name, std::string("A"));
    CHECK(!nearestPlayer(players, Dimension::End, 0, 0, 0, 7).has_value());
}
