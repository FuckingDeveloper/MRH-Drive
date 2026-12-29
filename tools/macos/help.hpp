// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "session.hpp"
#import <Cocoa/Cocoa.h>

@interface PreviewWindow : NSWindow
@end

@interface PreviewHelp : NSPanel
- (instancetype)initBeside:(NSWindow *)main session:(preview::Session &)session;
- (void)updateSession:(const preview::Session &)session;
- (void)toggle;
@end
