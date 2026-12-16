/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// OSTest.cpp: Unit test for misc pws_os functions

#include "os/media.h"
#include "os/dir.h"
#include "os/file.h"

#ifdef __PWS_MACINTOSH__
#include <cerrno>
#include <cstdarg>
#include <cwchar>

#include "os/mac/pws_str.h"
#endif

#ifndef WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

#include "gtest/gtest.h"

TEST(OSTest, testMedia)
{
  EXPECT_EQ(_T("unknown"), pws_os::GetMediaType(_T("nosuchfile")));
  EXPECT_EQ(_T("text/plain"), pws_os::GetMediaType(_T("data/text1.txt")));
  EXPECT_EQ(_T("image/jpeg"), pws_os::GetMediaType(_T("data/image1.jpg")));
}

TEST(OSTest, testPath)
{
  #ifdef WIN32
  const stringT path_sep(_T("\\"));
  const stringT in_drive(_T("C:"));
  #else
  const stringT path_sep(_T("/"));
  const stringT in_drive(_T(""));
  #endif

  const stringT in_dir = path_sep + _T("dir1") + path_sep + _T("b") + path_sep;
  const stringT in_file = _T("filename");
  const stringT in_ext = _T(".ext");
  const stringT in_path =  in_drive + in_dir + in_file + in_ext;

  stringT out_drive, out_dir, out_file, out_ext, out_path;

  EXPECT_TRUE(pws_os::splitpath(in_path, out_drive, out_dir, out_file, out_ext));

  EXPECT_EQ(in_drive, out_drive);
  EXPECT_EQ(in_dir, out_dir);
  EXPECT_EQ(in_file, out_file);
  EXPECT_EQ(in_ext, out_ext);

  out_path = pws_os::makepath(in_drive, in_dir, in_file, in_ext);
  EXPECT_EQ(in_path, out_path);
}

TEST(OSTest, testNullFileOperations)
{
  EXPECT_EQ(0, pws_os::FFlush(nullptr));
  EXPECT_EQ(0, pws_os::FClose(nullptr));
  EXPECT_EQ(0, pws_os::FFlushAndClose(nullptr));
}

#ifndef WIN32
// sadly, couldn't find a way to write an equivalent test on Windows.
TEST(OSTest, testFlushAndCloseAfterFlushFailure)
{
  int pipeDescriptors[2];
  ASSERT_EQ(0, pipe(pipeDescriptors));

  std::FILE *fd = fdopen(pipeDescriptors[1], "w");
  ASSERT_NE(nullptr, fd);
  const int fileDescriptor = fileno(fd);
  ASSERT_NE(-1, fileDescriptor);

  ASSERT_EQ(1U, fwrite("x", 1, 1, fd));
  // The stdio flush succeeds, but the OS-level sync fails because a pipe
  // has no backing storage to synchronize.
  EXPECT_EQ(EOF, pws_os::FFlushAndClose(fd));
  EXPECT_EQ(-1, fcntl(fileDescriptor, F_GETFD));

  close(pipeDescriptors[0]);
}
#endif

#ifdef __PWS_MACINTOSH__
namespace {

int WidePrint(wchar_t *buffer, size_t size, int &error, const wchar_t *format, ...)
{
  va_list args;
  va_start(args, format);
  errno = 0;
  const int result = std::vswprintf(buffer, size, format, args);
  error = errno;
  va_end(args);
  return result;
}

unsigned int FormatBufferSize(const wchar_t *format, ...)
{
  va_list args;
  va_start(args, format);
  const unsigned int size = pws_os::GetStringBufSize(format, args);
  va_end(args);
  return size;
}

} // namespace

TEST(OSTest, testVswprintfTruncation)
{
  wchar_t buffer[4] = {L'x', L'x', L'x', L'x'};
  int error;
  const int result = WidePrint(buffer, NumberOf(buffer), error, L"%ls", L"abcd");

  EXPECT_EQ(-1, result);
  EXPECT_EQ(EOVERFLOW, error);
  EXPECT_EQ(L'\0', buffer[3]);
  EXPECT_EQ(L"abc", std::wstring(buffer, 3));

  buffer[3] = L'x';
  EXPECT_EQ(3, WidePrint(buffer, NumberOf(buffer), error, L"%ls", L"xyz"));
  EXPECT_EQ(L'\0', buffer[3]);
  EXPECT_EQ(L"xyz", std::wstring(buffer, 3));
}

TEST(OSTest, testGetStringBufSize)
{
  const std::wstring text(40, L'a');
  EXPECT_EQ(44U, FormatBufferSize(L"%ls:%d", text.c_str(), 23));
  EXPECT_EQ(1U, FormatBufferSize(L"%ls", L""));
}

TEST(OSTest, testGetStringBufSizeOnEncodingError)
{
  // Use a surrogate code point to cause a conversion error on macOS.
  EXPECT_EQ(0U, FormatBufferSize(L"%lc", static_cast<std::wint_t>(0xD800)));
}
#endif
