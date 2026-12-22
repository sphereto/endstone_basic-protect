#include "logging/cause_name.h"

#include "logging/ascii_lowercase.h"

namespace basic_protect {

std::string causeName(std::string_view type)
{
    const std::size_t colon = type.rfind(':');
    if (colon != std::string_view::npos) {
        type.remove_prefix(colon + 1);
    }
    if (type.empty()) {
        return "#unknown";
    }
    return "#" + asciiLowercase(type);
}

} // namespace basic_protect
