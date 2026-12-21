#include "plugin.h"

#include "version.h"

#include <endstone/logger.h>

// Plugin metadata: name, version, main class, commands and permissions.
// Every command needs a command(...) entry and a permission(...) entry here.
ENDSTONE_PLUGIN(/*name=*/"basic_protect", /*version=*/BASIC_PROTECT_VERSION,
                /*main_class=*/basic_protect::BasicProtectPlugin)
{
    prefix = "BasicProtect";
    description =
        "CoreProtect-style block, mob and player action logging with fast rollback for Endstone Bedrock servers";
    website = "https://github.com/Sphereto/endstone_basic-protect";
    authors = {"Sphereto"};
}

namespace basic_protect {

void BasicProtectPlugin::onEnable()
{
    getLogger().info("{} enabled", getName());
}

void BasicProtectPlugin::onDisable()
{
    getLogger().info("{} disabled", getName());
}

} // namespace basic_protect
