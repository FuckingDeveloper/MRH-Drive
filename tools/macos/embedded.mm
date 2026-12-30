// SPDX-License-Identifier: MPL-2.0
#include "session.hpp"
#import <Cocoa/Cocoa.h>

#ifndef MRH_WITH_ECOSYSTEM
std::shared_ptr<preview::Embedded> preview::makeGuest() {
    return {};
}
#else
#include "mrh/ipc.hpp"
#include "mrh/screen.hpp"
#include <atomic>
#include <ctime>

namespace preview {
namespace {
// The timer consumes completed replies. A slow or absent service must never
// block AppKit or queue an unbounded number of frames.
struct Pending {
    std::atomic<bool> done{false};
    mrh::Snapshot snapshot{};
    bool ok = false;
    unsigned speed = 0, gear = 0, rpm = 0;
    uint64_t stamp = 0;
};

class Ecosystem final : public Embedded {
    NSTask *child = nil;
    NSString *directory = nil;
    std::shared_ptr<Pending> job;
    mrh::Screen screen;
    mrh::DriveHistory history;
    std::vector<uint32_t> frame;
    uint64_t next = 0, deadline = 0;
    bool redraw = true, first = true;
    bool updating = false;

    bool launch() {
        NSString *base = NSFileManager.defaultManager.currentDirectoryPath;
        directory = [base stringByAppendingPathComponent:@"build/preview/user-state/ecosystem"];
        NSError *err = nil;
        if (![NSFileManager.defaultManager createDirectoryAtPath:directory
                                     withIntermediateDirectories:YES
                                                      attributes:@{
                                                          NSFilePosixPermissions : @0700
                                                      }
                                                           error:&err]) {
            fprintf(stderr, "Ecosystem profile: %s\n", err.localizedDescription.UTF8String);
            return false;
        }
        NSURL *bin = [NSBundle.mainBundle.executableURL URLByDeletingLastPathComponent];
        child = [[NSTask alloc] init];
        child.executableURL = [bin URLByAppendingPathComponent:@"ecosystem/mrh-service"];
        child.arguments = @[ @"--drive", directory ];
        if (![child launchAndReturnError:&err]) {
            fprintf(stderr, "Ecosystem service: %s\n", err.localizedDescription.UTF8String);
            child = nil;
            return false;
        }
        pid = child.processIdentifier;
        running = screen.connecting = true;
        deadline = mrh::clock_ms() + 2500;
        next = 0;
        return true;
    }

    void submit(const Session &s, uint64_t now) {
        auto pending = std::make_shared<Pending>();
        const auto &t = s.instruments;
        pending->speed = t.hasSpeed ? t.speed : mrh::DriveHistory::missing;
        pending->gear = t.gear;
        pending->rpm = s.drive.connected ? s.drive.rpm : 65535;
        pending->stamp = now;
        job = pending;
        NSString *root = directory;
        const auto command = screen.take();
        updating = command.action != mrh::Action::Read;
        next = now + 200;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
          const char *path = root.fileSystemRepresentation;
          mrh::Snapshot status{};
          const bool write = command.action != mrh::Action::Read;
          const auto sample = mrh::drive_sample(pending->speed, pending->gear, pending->rpm);
          pending->ok = (!write || mrh::exchange(path, command, status)) &&
                        mrh::exchange(path, sample, pending->snapshot) &&
                        pending->snapshot.result == mrh::Result::Ok;
          if (write && pending->ok) {
              pending->snapshot.result = status.result;
          }
          pending->done.store(true);
        });
    }

    void consume() {
        if (!job || !job->done.load()) {
            return;
        }
        updating = false;
        screen.update(job->ok, job->snapshot);
        online = screen.online;
        if (online || mrh::clock_ms() >= deadline) {
            screen.connecting = false;
        }
        if (screen.connecting) {
            next = 0;
        }
        const auto &data = screen.data;
        recording = data.recording;
        buffered = data.buffered;
        eventSamples = data.event.count;
        remainingMs = data.event.remaining_ms;
        sequence = data.recent[0].sequence;
        lastEvent = data.recent[0].raw;
        if (screen.online && data.vehicle) {
            history.add(job->stamp, job->speed, job->gear);
        } else {
            history = {};
        }
        job.reset();
        redraw = true;
    }

    void draw(Session &s) {
        const auto stamp = time(nullptr);
        struct tm local{};
        if (localtime_r(&stamp, &local)) {
            screen.hour = local.tm_hour;
            screen.minute = local.tm_min;
        }
        frame.resize(mrh::kWidth * mrh::kHeight);
        screen.render(frame.data());
        if (s.width == mrh::kWidth && s.height == mrh::kHeight) {
            memcpy(s.pixels.data(), frame.data(), s.pixels.size());
            return;
        }
        for (int y = 0; y < s.height; ++y) {
            const size_t row = (y * mrh::kHeight / s.height) * mrh::kWidth;
            for (int x = 0; x < s.width; ++x) {
                const auto px = frame[row + x * mrh::kWidth / s.width];
                memcpy(&s.pixels[4 * (y * s.width + x)], &px, 4);
            }
        }
    }

public:
    ~Ecosystem() override {
        stop();
    }

    bool open(bool russian) override {
        if (!child.running && !launch()) {
            return false;
        }
        if (first) {
            screen.russian = russian;
        }
        first = false;
        screen.drive = &history;
        screen.exit = false;
        visible = redraw = true;
        return true;
    }

    void stop() override {
        if (child.running) {
            [child terminate];
        }
        child = nil;
        running = recording = visible = online = screen.connecting = false;
        lastEvent.clear();
        pid = 0;
        sequence = buffered = eventSamples = remainingMs = 0;
        job.reset();
        history = {};
        updating = false;
        screen.update(false, {});
    }

    void key(unsigned key, bool repeat) override {
        using mrh::Key;
        if (repeat && (key == 27 || key == 'o' || key == 'b' || key == NSDeleteCharacter ||
                       key == ' ' || key == 'e' || key == 3 || key == '\r')) {
            return;
        }
        switch (key) {
        case 'o':
            screen.show(mrh::Page::Settings);
            break;
        case 'm':
            screen.exit = true;
            break;
        case 'a':
        case NSLeftArrowFunctionKey:
            screen.key(Key::Left);
            break;
        case 'd':
        case NSRightArrowFunctionKey:
            screen.key(Key::Right);
            break;
        case NSDownArrowFunctionKey:
            screen.key(Key::Down);
            break;
        case NSUpArrowFunctionKey:
            screen.key(Key::Up);
            break;
        case 27:
        case 'b':
        case NSDeleteCharacter:
            screen.key(Key::Back);
            break;
        case 'e':
        case ' ':
        case '\r':
        case 3:
            if (!updating) {
                screen.key(Key::Enter);
            }
            break;
        case '\t':
            screen.key(Key::Next);
            break;
        case NSBackTabCharacter:
            screen.key(Key::Prev);
            break;
        }
        redraw = true;
    }

    void tap(int x, int y) override {
        if (!updating || y < 86) {
            screen.tap(x, y);
        }
        redraw = true;
    }

    bool tick(Session &s, uint64_t now) override {
        if (visible && screen.exit) {
            visible = false;
        }
        if (running && !child.running) {
            const bool wasVisible = visible;
            stop();
            visible = wasVisible;
            redraw = true;
        }
        consume();
        if (running && !job && (now >= next || screen.pending.action != mrh::Action::Read)) {
            submit(s, now);
        }
        if (!visible || !redraw) {
            return false;
        }
        draw(s);
        redraw = false;
        return true;
    }
};
} // namespace

std::shared_ptr<Embedded> makeGuest() {
    return std::make_shared<Ecosystem>();
}
} // namespace preview
#endif
