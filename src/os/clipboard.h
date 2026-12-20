/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

#ifndef __CLIPBOARD_H
#define __CLIPBOARD_H

namespace pws_os {
  /**
  * macOS: Clear the Drag and Drop pasteboard
  * Other systems: not implemented
  */
#ifdef __WXMAC__
  void clearDragData();
#else
  inline void clearDragData() {};
#endif
};

#endif // !__CLIPBOARD_H
