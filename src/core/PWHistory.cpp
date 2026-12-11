/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
/// \file PWHistory.cpp
//-----------------------------------------------------------------------------
#include "PWHistory.h"
#include "StringXStream.h"

#include <sstream>
#include <iomanip>
#include <algorithm> // for sort, any_of
#include <cstdint>

using namespace std;

namespace {
constexpr size_t MAX_PASSWORD_LENGTH = 0xffff; // Four hex digits in the history record

// A candidate row refers to the original StringX. Copy the password only
// after selecting a length convention for the field.
struct HistoryRecord {
  time_t timestamp;
  size_t offset;
  size_t length;
};

// On 16-bit wchar_t, a supplementary code point is stored as a surrogate pair.
bool IsHighSurrogate(uint32_t ch)
{
  return ch >= 0xd800 && ch <= 0xdbff;
}

bool IsLowSurrogate(uint32_t ch)
{
  return ch >= 0xdc00 && ch <= 0xdfff;
}

// The two lengths can differ only for supplementary Unicode characters.
bool NeedsUnicodeLengthCheck(const StringX &text)
{
  return any_of(text.begin(), text.end(), [](wchar_t ch) {
    const auto code = static_cast<uint32_t>(ch);
    return code > 0xffff || IsHighSurrogate(code) || IsLowSurrogate(code);
  });
}

// Read a fixed-width number, requiring every character to be a hex digit.
bool ReadHex(const StringX &text, size_t &offset, size_t digits, uint32_t &value)
{
  if (digits > text.size() - offset)
    return false;

  value = 0;
  for (size_t i = 0; i < digits; ++i) {
    const auto ch = text[offset++];
    if (ch >= L'0' && ch <= L'9')
      value = 16 * value + (ch - L'0');
    else if (ch >= L'a' && ch <= L'f')
      value = 16 * value + (ch - L'a' + 10);
    else if (ch >= L'A' && ch <= L'F')
      value = 16 * value + (ch - L'A' + 10);
    else
      return false;
  }
  return true;
}

// Advance the native StringX offset by the recorded password length, counted
// in UTF-16 code units or Unicode code points. Keep surrogate pairs together.
bool ReadPassword(const StringX &text, size_t &offset, size_t length, bool utf16)
{
  while (length != 0 && offset < text.size()) {
    const auto ch = static_cast<uint32_t>(text[offset++]);
    // The file's text decoder stops at a NUL code unit.
    if (ch == 0)
      return false;
    size_t units = 1;
    if (sizeof(wchar_t) == 2 && IsHighSurrogate(ch)) {
      if (offset == text.size() || !IsLowSurrogate(text[offset]))
        return false;
      ++offset;
      units = utf16 ? 2 : 1;
    } else if (IsHighSurrogate(ch) || IsLowSurrogate(ch) || ch > 0x10ffff) {
      return false;
    } else if (utf16 && ch > 0xffff) {
      units = 2;
    }
    if (units > length)
      return false;
    length -= units;
  }
  return length == 0;
}

// Try one length convention for the whole field. A successful parse consumes
// exactly the declared number of rows and reaches the end of the field.
bool ReadHistory(const StringX &text, size_t offset, size_t count, bool utf16,
                 vector<HistoryRecord> *records = nullptr)
{
  for (size_t i = 0; i < count; ++i) {
    uint32_t timestamp, length;
    if (!ReadHex(text, offset, 8, timestamp) ||
        !ReadHex(text, offset, 4, length) || length == 0)
      return false;

    const size_t start = offset;
    if (!ReadPassword(text, offset, length, utf16))
      return false;
    if (records != nullptr)
      records->push_back({static_cast<time_t>(timestamp), start, offset - start});
  }
  return offset == text.size();
}
}

// This is the canonical sort order for storing and comparing the history list
void PWHistList::sortList()
{
  // Make sure entries are sorted oldest first.  This is consistent with
  // other routines that expect the newest entries to be at the end.
  std::sort( begin(), end(),
            [](const PWHistEntry& first, const PWHistEntry& second) -> bool {
                return first.changetttdate < second.changetttdate;
              }
  );
}

// Parse a string in the canonical history format and build an object
PWHistList::PWHistList(const StringX &pwh_str, PWSUtil::TMC time_format)
{
  // Return boolean value stating if PWHistory status is active
  m_saveHistory = false;
  m_maxEntries = m_numErr = 0;
  const size_t len = pwh_str.length();

  if (len < 5) {
    m_numErr = len != 0 ? 1 : 0;
    return;
  }
  bool bStatus = pwh_str[0] != static_cast<charT>('0');

  // Windows and Android count UTF-16 code units. Other writers have
  // counted Unicode code points.
  if (NeedsUnicodeLengthCheck(pwh_str)) {
    m_originalHistory = pwh_str;
    m_saveHistory = bStatus;
    size_t offset = 1;
    uint32_t maxEntries, count;
    if (ReadHex(pwh_str, offset, 2, maxEntries)) {
      m_maxEntries = maxEntries;
      if ((pwh_str[0] == L'0' || pwh_str[0] == L'1') &&
          ReadHex(pwh_str, offset, 2, count)) {
        vector<HistoryRecord> utf16, codePoints;
        const bool validUtf16 = ReadHistory(pwh_str, offset, count, true, &utf16);
        const bool validCodePoints = ReadHistory(pwh_str, offset, count, false, &codePoints);
        // Two complete parses with a supplementary character have different
        // password boundaries. Keep the original unless one parse is unique.
        if (validUtf16 != validCodePoints) {
          for (const auto &record : validUtf16 ? utf16 : codePoints) {
            PWHistEntry entry;
            entry.changetttdate = record.timestamp;
            entry.changedate = ConvertToDateTimeString(record.timestamp, time_format);
            if (entry.changedate.empty())
              entry.changedate = L"1970-01-01 00:00:00";
            entry.password = pwh_str.substr(record.offset, record.length);
            addEntry(entry);
          }
          sortList();
          return;
        }
      }
    }
    m_hasUndecodedHistory = true;
    m_numErr = 1;
    return;
  }

  int n;
  iStringXStream ism(StringX(pwh_str, 1, 2)); // max history 1 byte hex
  ism >> hex >> m_maxEntries;
  if (!ism)
  {
    m_numErr = static_cast<size_t>(-1);
    return;
  }

  iStringXStream isn(StringX(pwh_str, 3, 2)); // cur # entries 1 byte hex
  isn >> hex >> n;
  if (!isn)
  {
    m_numErr = static_cast<size_t>(-1);
    return;
  }
  // Sanity check: Each entry has at least 12 bytes representing
  // time + pw length
  // so if pwh_s isn't long enough check if it contains integral number of history records
  if (len - 5 < static_cast<unsigned>(12 * n)) {
    size_t offset = 5;
    bool err=false;
    while (offset < len) {
      offset += 8; //date
      if (offset + 4 >= len) { //passwd len
        err = true;
        break;
      }
      iStringXStream ispwlen(StringX(pwh_str, offset, 4)); // pw length 2 byte hex
      if (!ispwlen){
        err = true;
        break;
      }
      int ipwlen = 0;
      ispwlen >> hex >> ipwlen;
      if ( (ipwlen <= 0) || (offset + 4 + ipwlen > len) ) {
        err = true;
        break;
      }
      offset += 4 + ipwlen;
    }
    if ( err || (offset != len) ) {
      m_numErr = n;
      return;
    }
    //number of errors will be counted later
  }

  // Case when password history field is too long and no passwords present
  if (n == 0 && pwh_str.length() != 5) {
    m_numErr = static_cast<size_t>(-1);
    m_saveHistory = bStatus;
    return;
  }

  size_t offset = 1 + 2 + 2; // where to extract the next token from pwh_s

  for (int i = 0; i < n; i++) {
    if (offset >= len) {
      // Trying to read past end of buffer!
      m_numErr++;
      break;
    }

    PWHistEntry pwh_ent;
    uint32_t t = 0;
    iStringXStream ist(StringX(pwh_str, offset, 8)); // time in 4 byte hex
    ist >> hex >> t;
    // Note: t == 0 - means time is unknown - quite possible for the
    // oldest saved password
    if (!ist) {
      // Invalid time of password change
      m_numErr++;
      continue;
    }

    offset += 8;
    if (offset >= pwh_str.length())
      break;

    pwh_ent.changetttdate = static_cast<time_t>(t);
    pwh_ent.changedate = ConvertToDateTimeString(static_cast<time_t>(t), time_format);
    if (pwh_ent.changedate.empty()) {
      //                       1234567890123456789
      pwh_ent.changedate = _T("1970-01-01 00:00:00");
    }

    iStringXStream ispwlen(StringX(pwh_str, offset, 4)); // pw length 2 byte hex
    int ipwlen = 0;
    ispwlen >> hex >> ipwlen;
    if (offset + 4 + ipwlen > pwh_str.length())
      break;

    if (!ispwlen || ipwlen == 0) {
      // Invalid password length of zero
      m_numErr++;
      continue;
    }

    offset += 4;
    const StringX pw(pwh_str, offset, ipwlen);
    pwh_ent.password = pw;
    offset += ipwlen;
    addEntry(pwh_ent);
  }
  sortList();   // Old DB entries might not be in the "proper" order

  m_numErr += n - size();
  m_saveHistory = bStatus;
}

StringX PWHistList::GetPreviousPassword(const StringX &pwh_str)
{
  if (pwh_str == _T("0") || pwh_str == _T("00000")) {
    return _T("");
  } else {
    // Get all history entries
    PWHistList pwhistlist(pwh_str, PWSUtil::TMC_EXPORT_IMPORT);

    // If none yet saved, then don't return anything
    if (pwhistlist.empty())
      return _T("");

    // Sort in date order and return last saved
    pwhistlist.sortList();
    return pwhistlist.back().password;
  }
}

StringX PWHistList::MakePWHistoryHeader(bool status, size_t pwh_max, size_t pwh_num)
{
  constexpr size_t MAX_PWHISTORY = 255;
  if (pwh_max > MAX_PWHISTORY)
    throw _T("Internal error: max history exceeded");
  if (pwh_num > MAX_PWHISTORY)
    throw _T("Internal error: history list too large");
  ostringstreamT os;
  os.fill(charT('0'));
  os << hex << setw(1) << status
     << setw(2) << pwh_max << setw(2) << pwh_num;
  return os.str().c_str();
}

PWHistList::operator StringX() {
  StringX history;
  if (TryEncode(history))
    return history;
  return m_originalHistory;
}

// Sort and trim before encoding, so retired rows do not prevent an update.
bool PWHistList::TryEncode(StringX &history)
{
  if (hasUndecodedHistory()) {
    history = m_originalHistory;
    return true;
  }

  // Make sure the list is sorted in the proper order
  sortList();

  // If the number of entries is greater than the max allowed,
  // trim the list from the front, discarding the oldest.
  size_t num = size();
  if (num > m_maxEntries) {
    PWHistVect hv(begin() + (num - m_maxEntries), end());
    ASSERT(hv.size() == m_maxEntries);
    assign(hv.begin(), hv.end());
  }

  // Format uses minimum widths. The record requires exactly eight hex
  // digits for the timestamp and four for the password length.
  if (any_of(begin(), end(), [](const PWHistEntry &entry) {
        return static_cast<uint64_t>(entry.changetttdate) > UINT32_MAX ||
               entry.password.length() > MAX_PASSWORD_LENGTH;
      }))
    return false;

  // Now create the string version, starting with a header...
  StringX buffer;
  StringX new_PWHistory = MakePWHistoryHeader();

  // Encode each of the history entries into the string format
  for (auto iter = begin(); iter != end(); iter++) {
    Format(buffer, L"%08lx%04lx",
           static_cast<unsigned long>(iter->changetttdate),
           static_cast<unsigned long>(iter->password.length()));
    new_PWHistory += buffer;
    new_PWHistory += iter->password;
  }
  // A new native encoding can still fit the other length convention.
  // Keep the original field if the result could not be read back uniquely.
  const bool nativeUtf16 = sizeof(wchar_t) == 2;
  if (!ReadHistory(new_PWHistory, 5, size(), nativeUtf16) ||
      (NeedsUnicodeLengthCheck(new_PWHistory) &&
       ReadHistory(new_PWHistory, 5, size(), !nativeUtf16)))
    return false;

  history.swap(new_PWHistory);
  return true;
}
