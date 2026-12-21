#include "logging/ascii_lowercase.h"

namespace basic_protect {

std::string asciiLowercase(std::string_view text)
{
    std::string result(text);
    for (char &letter : result) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return result;
}

} // namespace basic_protect
