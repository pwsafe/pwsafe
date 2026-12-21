/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

#import <AppKit/AppKit.h>
#import "os/clipboard.h"

// Clear the Drag-and-Drop pasteboard.  On macOS, this is separate
// from the general pasteboard used for copy/paste operations.
// wxWidgets does not have a function to do this.
void pws_os::clearDragData() {
    NSPasteboard *pboard = [NSPasteboard pasteboardWithName:NSPasteboardNameDrag];
    [pboard clearContents];
}
