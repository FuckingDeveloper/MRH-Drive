// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "session.hpp"
#import <Cocoa/Cocoa.h>

@interface ClusterPanel : NSPanel
- (instancetype)initWithSession:(preview::Session &)session;
- (void)showBeside:(NSWindow *)main help:(NSWindow *)help;
- (void)refresh;
@end

namespace preview {
constexpr CGFloat clusterWidth = 1600, clusterHeight = 664;
void drawCluster(const Session &session, NSRect bounds);
NSBitmapImageRep *clusterBitmap(const Session &session, CGFloat scale);
int clusterSnapshot(const Session &session, const char *path);
} // namespace preview
