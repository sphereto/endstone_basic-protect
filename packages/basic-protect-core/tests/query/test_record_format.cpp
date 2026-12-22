#include "query/record_format.h"
#include "test_framework.h"

using basic_protect::LogAction;
using basic_protect::LogRecord;
using basic_protect::NameTable;

TEST(ageFormatsUseTheNearestUnit)
{
    CHECK_EQ(basic_protect::formatAge(0), std::string("0s"));
    CHECK_EQ(basic_protect::formatAge(59), std::string("59s"));
    CHECK_EQ(basic_protect::formatAge(60), std::string("1m"));
    CHECK_EQ(basic_protect::formatAge(3599), std::string("59m"));
    CHECK_EQ(basic_protect::formatAge(3600), std::string("1.0h"));
    CHECK_EQ(basic_protect::formatAge(5400), std::string("1.5h"));
    CHECK_EQ(basic_protect::formatAge(86400 * 2), std::string("2.0d"));
}

TEST(negativeAgeShowsAsZero)
{
    CHECK_EQ(basic_protect::formatAge(-500), std::string("0s"));
}

TEST(describesBreakAndPlaceByTheirOwnBlock)
{
    NameTable names;
    LogRecord broke;
    broke.actor = names.intern("Steve");
    broke.old_type = names.intern("minecraft:stone");
    broke.action = LogAction::BlockBreak;
    CHECK_EQ(basic_protect::describeRecord(broke, names), std::string("Steve broke minecraft:stone"));

    LogRecord placed;
    placed.actor = broke.actor;
    placed.new_type = names.intern("minecraft:dirt");
    placed.action = LogAction::BlockPlace;
    CHECK_EQ(basic_protect::describeRecord(placed, names), std::string("Steve placed minecraft:dirt"));
}

TEST(describesCausesAndUnknownActors)
{
    NameTable names;
    LogRecord blast;
    blast.actor = names.intern("#tnt");
    blast.old_type = names.intern("minecraft:dirt");
    blast.action = LogAction::BlockExplode;
    CHECK_EQ(basic_protect::describeRecord(blast, names), std::string("#tnt exploded minecraft:dirt"));

    blast.actor = 0;
    CHECK_EQ(basic_protect::describeRecord(blast, names), std::string("unknown exploded minecraft:dirt"));
}

TEST(describesItemAmountsAndSessions)
{
    NameTable names;
    LogRecord drop;
    drop.actor = names.intern("Alex");
    drop.new_type = names.intern("minecraft:diamond");
    drop.amount = 12;
    drop.action = LogAction::ItemDrop;
    CHECK_EQ(basic_protect::describeRecord(drop, names), std::string("Alex dropped minecraft:diamond x12"));

    LogRecord join;
    join.actor = drop.actor;
    join.action = LogAction::SessionJoin;
    CHECK_EQ(basic_protect::describeRecord(join, names), std::string("Alex joined"));
}

TEST(missingTypeShowsAsAir)
{
    NameTable names;
    LogRecord record;
    record.actor = names.intern("Steve");
    record.action = LogAction::BlockPlace;
    CHECK_EQ(basic_protect::describeRecord(record, names), std::string("Steve placed air"));
}

TEST(aSuspectIsShownAsAGuess)
{
    NameTable names;
    LogRecord blast;
    blast.actor = names.intern("#tnt");
    blast.old_type = names.intern("minecraft:dirt");
    blast.action = LogAction::BlockExplode;
    blast.suspect = names.intern("Steve");
    blast.suspect_distance = 6;
    CHECK_EQ(basic_protect::describeRecord(blast, names),
             std::string("#tnt exploded minecraft:dirt (nearest player, a guess: Steve, 6 blocks)"));
    blast.suspect_distance = 1;
    CHECK(basic_protect::describeRecord(blast, names).find("1 block)") != std::string::npos);
}
