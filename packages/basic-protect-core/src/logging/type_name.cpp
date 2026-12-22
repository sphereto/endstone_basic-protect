#include "logging/type_name.h"

#include "logging/ascii_lowercase.h"

namespace basic_protect {

std::string normalizeTypeName(std::string_view name)
{
    std::string lowered = asciiLowercase(name);
    if (lowered.find(':') == std::string::npos) {
        lowered.insert(0, "minecraft:");
    }
    return lowered;
}

} // namespace basic_protect
