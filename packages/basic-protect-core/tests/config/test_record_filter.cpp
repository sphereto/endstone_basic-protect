#include "config/record_filter.h"
#include "test_framework.h"

using basic_protect::Dimension;
using basic_protect::FilterConfig;
using basic_protect::RecordFilter;

TEST(defaultFilterIgnoresNothing)
{
    const RecordFilter filter{FilterConfig{}};
    CHECK(filter.dimensionLogged(Dimension::Overworld));
    CHECK(filter.dimensionLogged(Dimension::End));
    CHECK(!filter.playerIgnored("Steve"));
    CHECK(!filter.blockIgnored("minecraft:stone"));
    CHECK(!filter.mobIgnored("minecraft:zombie"));
}

TEST(filterLeavesOutWhatIsListed)
{
    FilterConfig config;
    config.dimensions = {Dimension::Nether};
    config.ignore_players = {"adminalex"};
    config.ignore_blocks = {"minecraft:grass_block"};
    config.ignore_mobs = {"minecraft:bat"};
    const RecordFilter filter{config};
    CHECK(filter.dimensionLogged(Dimension::Nether));
    CHECK(!filter.dimensionLogged(Dimension::Overworld));
    CHECK(filter.playerIgnored("AdminAlex"));
    CHECK(filter.blockIgnored("minecraft:grass_block"));
    CHECK(!filter.blockIgnored("minecraft:stone"));
    CHECK(filter.mobIgnored("minecraft:bat"));
}
