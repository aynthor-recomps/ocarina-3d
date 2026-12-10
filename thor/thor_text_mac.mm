// thor_text (thor_panel.h) on macOS: Core Text, in the system's rounded font (the nearest to the game's own).
#include "thor_panel.h"

#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>

#include <cmath>

bool thor_text(const std::string &s, float px, uint32_t rgba, bool bold, float outline, std::vector<uint32_t> &out, int &w, int &h) {
    @autoreleasepool {
        NSFont *f = [NSFont systemFontOfSize:px weight:bold ? NSFontWeightBold : NSFontWeightMedium];
        NSFontDescriptor *rd = [f.fontDescriptor fontDescriptorWithDesign:NSFontDescriptorSystemDesignRounded];
        if (rd) f = [NSFont fontWithDescriptor:rd size:px] ?: f;
        NSString *str = [NSString stringWithUTF8String:s.c_str()];
        if (!str) return false;
        const CGFloat r = (rgba & 255) / 255.0, g = ((rgba >> 8) & 255) / 255.0, b = ((rgba >> 16) & 255) / 255.0, a = (rgba >> 24) / 255.0;
        NSDictionary *attrs = @{(id)kCTFontAttributeName : f,
                                (id)kCTForegroundColorAttributeName : (id)[NSColor colorWithSRGBRed:r green:g blue:b alpha:a].CGColor,
                                (id)kCTKernAttributeName : @(px * 0.02)};
        CFAttributedStringRef as = (CFAttributedStringRef)[[NSAttributedString alloc] initWithString:str attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString(as);
        CGFloat asc = 0, desc = 0, lead = 0;
        const double tw = CTLineGetTypographicBounds(line, &asc, &desc, &lead);
        const int pad = (int)std::ceil(outline) + 2;
        w = (int)std::ceil(tw) + 2 * pad;
        h = (int)std::ceil(asc + desc) + 2 * pad;
        out.assign((size_t)w * h, 0);
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate(out.data(), w, h, 8, (size_t)w * 4, cs, (uint32_t)kCGImageAlphaPremultipliedLast | (uint32_t)kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);
        CGContextSetShouldAntialias(c, true);
        CGContextSetTextPosition(c, pad, pad + desc);
        if (outline > 0) {  // the dark outline under the text: its glyphs stroked, round-joined
            CGContextSetTextDrawingMode(c, kCGTextStroke);
            CGContextSetLineWidth(c, outline * 2);
            CGContextSetLineJoin(c, kCGLineJoinRound);
            CGContextSetRGBStrokeColor(c, 0.08, 0.08, 0.10, 1);
            NSMutableDictionary *dark = [attrs mutableCopy];
            dark[(id)kCTForegroundColorFromContextAttributeName] = @YES;
            CFAttributedStringRef das = (CFAttributedStringRef)[[NSAttributedString alloc] initWithString:str attributes:dark];
            CTLineRef dl = CTLineCreateWithAttributedString(das);
            CTLineDraw(dl, c);
            CFRelease(dl);
            CFRelease(das);
            [dark release];
            CGContextSetTextDrawingMode(c, kCGTextFill);
            CGContextSetTextPosition(c, pad, pad + desc);
        }
        CTLineDraw(line, c);
        CGContextRelease(c);
        CFRelease(line);
        CFRelease(as);
        return true;
    }
}

