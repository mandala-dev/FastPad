#import <AppKit/AppKit.h>
#include <string_view>

bool copyToMacClipboard(std::string_view plain, std::string_view html)
{
    @autoreleasepool
    {
        auto* text = [[[NSString alloc] initWithBytes:plain.data() length:plain.size()
                                             encoding:NSUTF8StringEncoding] autorelease];
        if (!text)
            return false;
        auto* item = [[[NSPasteboardItem alloc] init] autorelease];
        if (![item setString:text forType:NSPasteboardTypeString] ||
            ![item setData:[NSData dataWithBytes:html.data() length:html.size()] forType:NSPasteboardTypeHTML])
            return false;
        auto* pasteboard = [NSPasteboard generalPasteboard];
        [pasteboard clearContents];
        return [pasteboard writeObjects:@[item]];
    }
}

long macClipboardChangeCount()
{
    @autoreleasepool
    {
        return [[NSPasteboard generalPasteboard] changeCount];
    }
}
