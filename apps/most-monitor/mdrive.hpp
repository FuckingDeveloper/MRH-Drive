// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_MONITOR_MDRIVE_HPP
#define NBT_MONITOR_MDRIVE_HPP

#include "nbt/bridge.h"
#include "nbt/fs.h"
#include "nbt/most_wire.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

// The Vehicle proxy names are from docs/most-functions.tsv. No CAN mapping
// or interpretation of the payload is assumed. The signed profile grants rx only.
class MDriveView {
public:
    explicit MDriveView(const char *view)
        : view_(view), selected_(0), link_(NBT_MOST_LINK_DETACHED), counts_(), preview_(),
          previous_(), sequence_(0), status_(false) {
    }

    bool enabled() const {
        return view_ != NULL;
    }

    bool configure(const char *get, bool health, int ready, int lease) {
        if (!enabled()) {
            return true;
        }
        if (get && strcmp(get, "off")) {
            return false;
        }
        if (!strcmp(view_, "c72")) {
            selected_ = 0xC72;
        } else if (!strcmp(view_, "cf3")) {
            selected_ = 0xCF3;
        } else if (!strcmp(view_, "d05")) {
            selected_ = 0xD05;
        } else if (strcmp(view_, "counts")) {
            return false;
        }
        const char *fd = getenv("NBT_STATUS_FD");
        status_ = !health && fd && !strcmp(fd, "5") && ready != 5 && lease != 5;
        return true;
    }

    void state(uint8_t link) {
        link_ = link;
        if (link != NBT_MOST_LINK_UP) {
            preview_[0] = 0;
        }
    }

    bool accept(const nbt_most_wire_message &m) {
        if (!enabled()) {
            return true;
        }
        if (m.fblock != 0x05) {
            return false;
        }
        unsigned index;
        switch (m.fkt) {
        case 0xC72:
            index = 0;
            break;
        case 0xCF3:
            index = 1;
            break;
        case 0xD05:
            index = 2;
            break;
        default:
            return false;
        }
        if (counts_[index] < 1000) {
            ++counts_[index];
        }
        if (m.fkt == selected_ && link_ == NBT_MOST_LINK_UP) {
            preview(m);
        }
        return true;
    }

    // The host can omit the optional status file. Keep capturing if it goes away.
    void publish() {
        if (!status_) {
            return;
        }
        char text[NBT_BRIDGE_STATUS_MAX + 1];
        const int length = label(text, sizeof(text));
        if (length <= 0 || static_cast<size_t>(length) >= sizeof(text) ||
            !strcmp(previous_, text)) {
            return;
        }
        char line[NBT_BRIDGE_STATUS_LINE_MAX + 1];
        const int n = nbt_bridge_status_format(++sequence_, text, line, sizeof(line));
        if (n < 0 || nbt_fs_status_write(5, line, static_cast<size_t>(n))) {
            fprintf(stderr, "MDrive status unavailable, capture continues\n");
            status_ = false;
            return;
        }
        memcpy(previous_, text, static_cast<size_t>(length) + 1);
    }

private:
    void preview(const nbt_most_wire_message &m) {
        // FFF.II OP plus up to seven bytes and a truncation marker.
        char hex[16];
        const size_t count = m.length > 7 ? 7 : m.length;
        const char *digits = "0123456789ABCDEF";
        size_t used = 0;
        for (size_t i = 0; i < count; ++i) {
            hex[used++] = digits[m.data[i] >> 4];
            hex[used++] = digits[m.data[i] & 15];
        }
        if (count < m.length) {
            hex[used++] = '+';
        }
        hex[used] = 0;
        const unsigned function = m.fkt & 0xFFFu;
        const int n = snprintf(preview_, sizeof(preview_), "%03X.%02X %c %s", function,
                               static_cast<unsigned>(m.inst), digits[m.op], used ? hex : "empty");
        if (n < 0 || static_cast<size_t>(n) >= sizeof(preview_)) {
            preview_[0] = 0;
        }
    }

    int label(char *text, size_t size) const {
        switch (link_) {
        case NBT_MOST_LINK_DETACHED:
            return snprintf(text, size, "MOST detached");
        case NBT_MOST_LINK_REGISTERING:
            return snprintf(text, size, "MOST registering");
        case NBT_MOST_LINK_REFUSED:
            return snprintf(text, size, "MOST refused");
        case NBT_MOST_LINK_COMM_LOST:
            return snprintf(text, size, "MOST link lost");
        }
        if (selected_) {
            if (preview_[0]) {
                return snprintf(text, size, "%s", preview_);
            }
            return snprintf(text, size, "%03X waiting", selected_);
        }
        char values[3][5];
        for (size_t i = 0; i < 3; ++i) {
            if (counts_[i] == 1000) {
                memcpy(values[i], "1k+", 4);
            } else {
                snprintf(values[i], sizeof(values[i]), "%u", counts_[i]);
            }
        }
        return snprintf(text, size, "C72:%s CF3:%s D05:%s", values[0], values[1], values[2]);
    }

    const char *view_;
    unsigned selected_;
    uint8_t link_;
    unsigned counts_[3];
    char preview_[NBT_BRIDGE_STATUS_MAX + 1];
    char previous_[NBT_BRIDGE_STATUS_MAX + 1];
    uint64_t sequence_;
    bool status_;
};

} // namespace
#endif
