// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_GUI_PREFERENCE_TEXT_HPP
#define NBT_GUI_PREFERENCE_TEXT_HPP

#include <errno.h>
#include <string.h>
#include <unistd.h>

namespace nbt {
namespace gui {

// Both menu profiles reserve the last byte for detecting oversized input.
template <size_t N> bool readPreferenceText(int fd, char (&record)[N]) {
    size_t used = 0;
    while (used < N) {
        const ssize_t n = read(fd, record + used, N - used);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            return false;
        }
        if (!n) {
            record[used] = 0;
            return used && !memchr(record, 0, used);
        }
        used += static_cast<size_t>(n);
    }
    return false;
}

} // namespace gui
} // namespace nbt
#endif
