#include "query/query_parser.h"
#include "test_framework.h"

using basic_protect::Dimension;
using basic_protect::LogAction;
using basic_protect::parseQuery;

TEST(parsesAFullQuery)
{
    const auto result = parseQuery("u:Steve,Alex t:3d2h r:20 a:break,place i:stone,minecraft:dirt e:tnt d:nether");
    CHECK(result.ok());
    CHECK_EQ(result.spec.users.size(), std::size_t{2});
    CHECK_EQ(result.spec.users[0], std::string("Steve"));
    CHECK_EQ(result.spec.seconds_ago.value_or(0), 3 * 86400 + 2 * 3600);
    CHECK_EQ(result.spec.radius.value_or(0), 20);
    CHECK_EQ(result.spec.actions.size(), std::size_t{2});
    CHECK_EQ(result.spec.include_types[0], std::string("minecraft:stone"));
    CHECK_EQ(result.spec.include_types[1], std::string("minecraft:dirt"));
    CHECK_EQ(result.spec.exclude_types[0], std::string("minecraft:tnt"));
    CHECK(result.spec.dimension.value() == Dimension::Nether);
}

TEST(emptyQueryIsValidAndEmpty)
{
    const auto result = parseQuery("   ");
    CHECK(result.ok());
    CHECK(result.spec.users.empty());
    CHECK(!result.spec.seconds_ago.has_value());
}

TEST(quotedNamesMayContainSpacesAndCommas)
{
    const auto result = parseQuery("u:\"Steve Smith\",Alex t:1h");
    CHECK(result.ok());
    CHECK_EQ(result.spec.users.size(), std::size_t{2});
    CHECK_EQ(result.spec.users[0], std::string("Steve Smith"));
    CHECK_EQ(result.spec.users[1], std::string("Alex"));
    CHECK_EQ(result.spec.seconds_ago.value_or(0), 3600);
}

TEST(causeNamesStartingWithHashAreAccepted)
{
    const auto result = parseQuery("u:#tnt,#creeper");
    CHECK(result.ok());
    CHECK_EQ(result.spec.users[0], std::string("#tnt"));
}

TEST(typesAreLowercasedAndGetANamespace)
{
    const auto result = parseQuery("i:STONE,Custom:Block");
    CHECK(result.ok());
    CHECK_EQ(result.spec.include_types[0], std::string("minecraft:stone"));
    CHECK_EQ(result.spec.include_types[1], std::string("custom:block"));
}

TEST(optionKeysIgnoreCaseAndActionGroupsExpand)
{
    const auto result = parseQuery("A:mob U:Steve");
    CHECK(result.ok());
    CHECK_EQ(result.spec.actions.size(), std::size_t{3});
    CHECK_EQ(result.spec.users[0], std::string("Steve"));
}

TEST(repeatedActionsAreListedOnce)
{
    const auto result = parseQuery("a:block,break");
    CHECK(result.ok());
    CHECK_EQ(result.spec.actions.size(), std::size_t{2});
}

TEST(syntaxErrorsGiveReadableMessages)
{
    CHECK(!parseQuery("Steve").ok());     // no option
    CHECK(!parseQuery(":x").ok());        // no key
    CHECK(!parseQuery("z:1").ok());       // unknown option
    CHECK(!parseQuery("u:").ok());        // no value
    CHECK(!parseQuery("u:a u:b").ok());   // given twice
    CHECK(!parseQuery("u:\"Steve").ok()); // unclosed quote
    CHECK(!parseQuery("t:5").ok());       // no unit
    CHECK(!parseQuery("t:1h,2h").ok());   // two values
    CHECK(!parseQuery("r:0").ok());
    CHECK(!parseQuery("r:abc").ok());
    CHECK(!parseQuery("r:-5").ok());
    CHECK(!parseQuery("r:99999999999").ok());
    CHECK(!parseQuery("a:dig").ok());
    CHECK(!parseQuery("d:mars").ok());
    CHECK(!parseQuery("u:,,").ok());
    CHECK(!parseQuery("u:\"\"").ok());
}

TEST(errorMessagesNameTheProblem)
{
    CHECK(parseQuery("a:dig").error.find("dig") != std::string::npos);
    CHECK(parseQuery("z:1").error.find("z:") != std::string::npos);
}

TEST(tooManyValuesAreRejected)
{
    std::string text = "u:";
    for (int i = 0; i < 101; ++i) {
        text += "p" + std::to_string(i) + ",";
    }
    CHECK(!parseQuery(text).ok());
    CHECK(!parseQuery("u:" + std::string(200, 'x')).ok());
}

TEST(dimensionNamesAcceptAliases)
{
    CHECK(basic_protect::parseDimension("Overworld").value() == Dimension::Overworld);
    CHECK(basic_protect::parseDimension("minecraft:the_end").value() == Dimension::End);
    CHECK(basic_protect::parseDimension("end").value() == Dimension::End);
    CHECK(!basic_protect::parseDimension("").has_value());
}
