/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

/**
 * \file MacOS-specific implementation of some wide-string related functionality
 */

#include <wchar.h>
#include "pws_str.h"
#include "../utf8conv.h"
#include <cerrno>
#include <cstdio>

int pws_os::wctoi(const wchar_t *s)
{
  return int(wcstol(s, NULL, 10));
}

double pws_os::wctof(const wchar_t *s)
{
  return double(wcstold(s, NULL));
}

/*
 * had to define this for gcc 4.0 on osx.
 * http://trac.wildfiregames.com/ticket/414
 */
int pws_os::wcscasecmp(const wchar_t* s1, const wchar_t* s2)
{
  wchar_t wc1, wc2;

  if (s1 == s2) 
    return 0; 

  do { 
    wc1 = towlower(*s1++); 
    wc2 = towlower(*s2++); 
    if (wc1 == L'\0') 
      break; 
  } 
  while (wc1 == wc2); 

  return wc1 - wc2; 
}

wchar_t* pws_os::wcsdup (const wchar_t *src)
{
  if (!src) return NULL;
  const size_t len = wcslen(src) + 1;
  wchar_t *dest = (wchar_t*)malloc(len*sizeof(wchar_t));
  if (!dest) {
    errno = ENOMEM;
    return NULL;
  }
  return (wchar_t *)memcpy(dest, src, len*sizeof(wchar_t));
}

/**
 * Get TCHAR buffer size by format string with parameters
 * @param[in] fmt - format string
 * @param[in] args - arguments for format string
 * @return buffer size including the null terminator, or 0 on error
*/
unsigned int pws_os::GetStringBufSize(const TCHAR *fmt, va_list args)
{
  for (unsigned int len = 16; ; len *= 2) {
    TCHAR *buffer = new TCHAR[len];
    // Darwin uses EOVERFLOW for truncation and for reaching the INT_MAX
    // character count limit. Only truncation writes a NUL to the last slot.
    buffer[len - 1] = L'x';
    va_list ar;
    va_copy(ar, args);
    errno = 0;
    const int written = vswprintf(buffer, len, fmt, ar);
    const bool truncated = errno == EOVERFLOW && buffer[len - 1] == L'\0';
    va_end(ar);
    delete[] buffer;

    if (written >= 0)
      return static_cast<unsigned int>(written) + 1;
    if (!truncated)
      return 0;
  }
}
