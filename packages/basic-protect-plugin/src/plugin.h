/// @file plugin.h
/// The plugin entry point: lifecycle and command routing. Behavior lives in the feature folders.

#pragma once

#include <endstone/plugin/plugin.h>

namespace basic_protect {

// Not final: ENDSTONE_PLUGIN derives its own class from this one.
class BasicProtectPlugin : public endstone::Plugin {
public:
    void onEnable() override;
    void onDisable() override;
};

} // namespace basic_protect
