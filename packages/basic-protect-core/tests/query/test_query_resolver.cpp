#include "query/query_resolver.h"
#include "test_framework.h"

using basic_protect::BlockPosition;
using basic_protect::Dimension;
using basic_protect::NameTable;
using basic_protect::QueryContext;
using basic_protect::resolveQuery;

namespace {

basic_protect::QuerySpec spec(std::string_view text)
{
    return basic_protect::parseQuery(text).spec;
}

} // namespace

TEST(resolverTurnsNamesIntoIds)
{
    NameTable names;
    const auto steve = names.intern("Steve");
    const auto stone = names.intern("minecraft:stone");
    const auto tnt = names.intern("minecraft:tnt");

    QueryContext context;
    context.now = 10'000;
    const auto resolved = resolveQuery(spec("u:steve i:stone e:tnt t:1h a:break"), names, context);
    CHECK(resolved.ok());
    CHECK(resolved.can_match);
    CHECK_EQ(resolved.query.actors.size(), std::size_t{1});
    CHECK_EQ(resolved.query.actors[0], steve);
    CHECK_EQ(resolved.query.types[0], stone);
    CHECK_EQ(resolved.query.exclude_types[0], tnt);
    CHECK_EQ(resolved.query.since, std::int64_t{10'000 - 3600});
    CHECK_EQ(resolved.query.actions.size(), std::size_t{1});
}

TEST(resolverNeverAddsNamesToTheTable)
{
    NameTable names;
    names.intern("Steve");
    QueryContext context;
    (void)resolveQuery(spec("u:Nobody i:nothing e:void"), names, context);
    CHECK_EQ(names.size(), std::size_t{1});
}

TEST(unknownUserOrTypeMeansNothingCanMatch)
{
    NameTable names;
    names.intern("Steve");
    QueryContext context;
    CHECK(!resolveQuery(spec("u:Nobody"), names, context).can_match);
    CHECK(!resolveQuery(spec("i:bedrock"), names, context).can_match);
    CHECK(resolveQuery(spec("u:Steve,Nobody"), names, context).can_match); // one known user is enough
}

TEST(unknownExcludedTypeSimplyExcludesNothing)
{
    NameTable names;
    QueryContext context;
    const auto resolved = resolveQuery(spec("e:bedrock"), names, context);
    CHECK(resolved.can_match);
    CHECK(resolved.query.exclude_types.empty());
}

TEST(timeNeverGoesBelowZero)
{
    NameTable names;
    QueryContext context;
    context.now = 100;
    CHECK_EQ(resolveQuery(spec("t:1d"), names, context).query.since, std::int64_t{0});
}

TEST(radiusBuildsABoxAroundTheSender)
{
    NameTable names;
    QueryContext context;
    context.origin = BlockPosition{Dimension::Nether, 100, 70, -50};
    const auto resolved = resolveQuery(spec("r:10"), names, context);
    CHECK(resolved.ok());
    CHECK(resolved.query.box.has_value());
    CHECK(resolved.query.box->dimension == Dimension::Nether);
    CHECK(resolved.query.box->contains(110, 80, -60));
    CHECK(!resolved.query.box->contains(111, 70, -50));
}

TEST(radiusNeedsAPositionAndRespectsTheLimit)
{
    NameTable names;
    QueryContext console;
    CHECK(!resolveQuery(spec("r:10"), names, console).ok());

    QueryContext player;
    player.origin = BlockPosition{};
    player.max_radius = 50;
    CHECK(!resolveQuery(spec("r:51"), names, player).ok());
    CHECK(resolveQuery(spec("r:50"), names, player).ok());
}

TEST(dimensionWithoutRadiusFiltersByDimension)
{
    NameTable names;
    QueryContext context;
    const auto resolved = resolveQuery(spec("d:end"), names, context);
    CHECK(resolved.ok());
    CHECK(!resolved.query.box.has_value());
    CHECK(resolved.query.dimension.value() == Dimension::End);
}

TEST(radiusAndADifferentDimensionTogetherIsAnError)
{
    NameTable names;
    QueryContext context;
    context.origin = BlockPosition{Dimension::Overworld, 0, 0, 0};
    CHECK(!resolveQuery(spec("r:5 d:nether"), names, context).ok());
    CHECK(resolveQuery(spec("r:5 d:overworld"), names, context).ok());
}
