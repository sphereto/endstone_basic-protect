#include "logging/block_states.h"
#include "test_framework.h"

using basic_protect::BlockStateValue;
using basic_protect::encodeBlockStates;
using basic_protect::parseBlockStates;

TEST(blockStatesEncodeSortedAndCanonical)
{
    const std::string text = encodeBlockStates({{"power", 3}, {"facing", std::string("north")}, {"open", true}});
    CHECK_EQ(text, std::string("facing=\"north\",open=true,power=3"));
    // The order the game lists the states in does not matter.
    CHECK_EQ(encodeBlockStates({{"open", true}, {"power", 3}, {"facing", std::string("north")}}), text);
}

TEST(noStatesIsEmptyText)
{
    CHECK_EQ(encodeBlockStates({}), std::string());
    const auto parsed = parseBlockStates("");
    CHECK(parsed.has_value());
    CHECK(parsed->empty());
}

TEST(blockStatesRoundTrip)
{
    const std::vector<BlockStateValue> original{
        {"a", false}, {"b", -7}, {"c", std::string("with, comma")}, {"d", std::string("quote \" and \\ slash")}};
    const auto parsed = parseBlockStates(encodeBlockStates(original));
    CHECK(parsed.has_value());
    CHECK_EQ(parsed->size(), std::size_t{4});
    CHECK_EQ(std::get<bool>((*parsed)[0].value), false);
    CHECK_EQ(std::get<int>((*parsed)[1].value), -7);
    CHECK_EQ(std::get<std::string>((*parsed)[2].value), std::string("with, comma"));
    CHECK_EQ(std::get<std::string>((*parsed)[3].value), std::string("quote \" and \\ slash"));
}

TEST(namespacedStateNamesAreAllowed)
{
    const auto parsed = parseBlockStates("minecraft:vertical_half=\"top\"");
    CHECK(parsed.has_value());
    CHECK_EQ((*parsed)[0].name, std::string("minecraft:vertical_half"));
}

TEST(damagedBlockStatesAreRejected)
{
    CHECK(!parseBlockStates("novalue").has_value());
    CHECK(!parseBlockStates("=true").has_value());
    CHECK(!parseBlockStates("a=").has_value());
    CHECK(!parseBlockStates("a=maybe").has_value());
    CHECK(!parseBlockStates("a=\"unclosed").has_value());
    CHECK(!parseBlockStates("a=\"x\\").has_value());
    CHECK(!parseBlockStates("a=1,a=2").has_value());
    CHECK(!parseBlockStates("a=1,").has_value());
    CHECK(!parseBlockStates("a=1 b=2").has_value());
    CHECK(!parseBlockStates("a=99999999999").has_value());
    CHECK(!parseBlockStates("a=\"x\"junk").has_value());
}
