// SPDX-License-Identifier: MPL-2.0
#import "cluster.hpp"
namespace preview {
NSBitmapImageRep *clusterBitmap(const Session &session, CGFloat scale) {
    const NSRect rect=NSMakeRect(0,0,clusterWidth,clusterHeight);
    NSBitmapImageRep *image=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
         pixelsWide:scale*clusterWidth pixelsHigh:scale*clusterHeight bitsPerSample:8
         samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
         bytesPerRow:0 bitsPerPixel:32];
    if(!image)return nil;
    NSGraphicsContext *ctx=[NSGraphicsContext graphicsContextWithBitmapImageRep:image];
    if(!ctx)return nil;
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx.CGContext flipped:YES];
    CGContextTranslateCTM(ctx.CGContext,0,clusterHeight*scale);
    CGContextScaleCTM(ctx.CGContext,scale,-scale);
    drawCluster(session,rect);
    [NSGraphicsContext restoreGraphicsState];
    return image;
}
int clusterSnapshot(const Session &session,const char *path) {
    NSBitmapImageRep *image=clusterBitmap(session,2);
    NSData *png=[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(![png writeToFile:[NSString stringWithUTF8String:path] atomically:YES])return 1;
    const auto &r=session.navigation.result;
    printf("%s · F82 · source=%u state=%u turn=%u metres=%u\n",path,
           unsigned(r.source),unsigned(r.state),r.shown.detail,nbt_hud_number(r.shown));
    return 0;
}
} // namespace preview

using preview::Session;
// Frame is little-endian 0xAARRGGBB. Ignore the car's transparency byte.
NSBitmapImageRep *bitmap(const Session &session) {
    NSBitmapImageRep *image =
        [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                pixelsWide:session.width
                                                pixelsHigh:session.height
                                             bitsPerSample:8
                                           samplesPerPixel:4
                                                  hasAlpha:YES
                                                  isPlanar:NO
                                            colorSpaceName:NSDeviceRGBColorSpace
                                               bytesPerRow:session.width * 4
                                              bitsPerPixel:32];
    unsigned char *out = image.bitmapData;
    if (!out) {
        return nil;
    }
    const auto &p = session.pixels;
    for (size_t i = 0; i < p.size(); i += 4) {
        out[i] = p[i + 2];
        out[i + 1] = p[i + 1];
        out[i + 2] = p[i];
        out[i + 3] = 255;
    }
    return image;
}

bool save(const Session &session, NSString *path) {
    NSData *png = [bitmap(session) representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if (![png writeToFile:path atomically:YES]) {
        fprintf(stderr, "Cannot save PNG to %s\n", path.fileSystemRepresentation);
        return false;
    }
    printf("%s (%d x %d)\n", path.fileSystemRepresentation, session.width, session.height);
    return true;
}
