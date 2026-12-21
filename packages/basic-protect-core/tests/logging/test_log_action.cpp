#include "logging/log_action.h"
#include "test_framework.h"

using basic_protect::LogAction;

TEST(actionNamesRoundTripThroughParseActions)
{
    for (int value = 1; value <= 14; ++value) {
        const auto action = basic_protect::actionFromValue(value);
        CHECK(action.has_value());
        const auto parsed = basic_protect::parseActions(basic_protect::actionName(*action));
        CHECK_EQ(parsed.size(), std::size_t{1});
        CHECK(parsed.front() == *action);
    }
}

TEST(actionFromValueRejectsUnknownNumbers)
{
    CHECK(!basic_protect::actionFromValue(0).has_value());
    CHECK(!basic_protect::actionFromValue(15).has_value());
    CHECK(!basic_protect::actionFromValue(-1).has_value());
    CHECK(!basic_protect::actionFromValue(256).has_value());
}

TEST(parseActionsExpandsGroupsAndIgnoresCase)
{
    CHECK_EQ(basic_protect::parseActions("block").size(), std::size_t{2});
    CHECK_EQ(basic_protect::parseActions("MOB").size(), std::size_t{3});
    CHECK_EQ(basic_protect::parseActions("Item").size(), std::size_t{2});
    CHECK_EQ(basic_protect::parseActions("session").size(), std::size_t{2});
    CHECK(basic_protect::parseActions("Break").front() == LogAction::BlockBreak);
}

TEST(parseActionsReturnsNothingForUnknownWords)
{
    CHECK(basic_protect::parseActions("").empty());
    CHECK(basic_protect::parseActions("dig").empty());
}

TEST(rollbackableActionsAreBlocksAndMobs)
{
    CHECK(basic_protect::isRollbackable(LogAction::BlockBreak));
    CHECK(basic_protect::isRollbackable(LogAction::BlockExplode));
    CHECK(basic_protect::isRollbackable(LogAction::MobKill));
    CHECK(!basic_protect::isRollbackable(LogAction::Interact));
    CHECK(!basic_protect::isRollbackable(LogAction::ContainerChange));
    CHECK(!basic_protect::isRollbackable(LogAction::SessionJoin));
    CHECK(!basic_protect::isRollbackable(LogAction::ItemDrop));
}
