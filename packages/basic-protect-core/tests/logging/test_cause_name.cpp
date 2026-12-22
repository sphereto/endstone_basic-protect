#include "logging/cause_name.h"
#include "test_framework.h"

TEST(causeNameDropsTheNamespaceAndAddsAHash)
{
    CHECK_EQ(basic_protect::causeName("minecraft:tnt"), std::string("#tnt"));
    CHECK_EQ(basic_protect::causeName("minecraft:wither_skull"), std::string("#wither_skull"));
    CHECK_EQ(basic_protect::causeName("custom_pack:big:boom"), std::string("#boom"));
}

TEST(causeNameLowercasesAndHandlesPlainWords)
{
    CHECK_EQ(basic_protect::causeName("Creeper"), std::string("#creeper"));
    CHECK_EQ(basic_protect::causeName("fall"), std::string("#fall"));
}

TEST(causeNameOfNothingIsUnknown)
{
    CHECK_EQ(basic_protect::causeName(""), std::string("#unknown"));
    CHECK_EQ(basic_protect::causeName("minecraft:"), std::string("#unknown"));
}
