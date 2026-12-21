#include "application/updates.h"

namespace click::application {

std::optional<Release> releaseNumber(std::string_view version) noexcept
{
    Release result {};
    bool first = true;
    for (int &number : result) {
        if (!first) {
            if (!version.starts_with('.')) {
                return std::nullopt;
            }
            version.remove_prefix(1);
        }
        first = false;
        int digits = 0;
        while (!version.empty() && version.front() >= '0' && version.front() <= '9') {
            if (digits == 4 || (digits > 0 && number == 0)) {
                return std::nullopt;
            }
            number = number * 10 + (version.front() - '0');
            version.remove_prefix(1);
            ++digits;
        }
        if (digits == 0) {
            return std::nullopt;
        }
    }
    if (!version.empty()) {
        return std::nullopt;
    }
    return result;
}

} // namespace click::application
