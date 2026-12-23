/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// FileV3Test.cpp: Unit test for V3 file format

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "core/PWSfileV1V2.h"
#include "core/PWSfileV3.h"
#include "os/file.h"
#include "core/PWScore.h"
#include "core/PWSdirs.h"
#include "core/PWSFilters.h"
#include "core/PWHistory.h"
#include "core/XML/XMLDefs.h"
#include <cstdio>
#include <cwchar>
#include <memory>
#include <set>
#include <vector>

#include "gtest/gtest.h"

class LegacyFileTest : public testing::Test
{
protected:
  const StringX fname = _T("LegacyFileTest.dat");
  const StringX passphrase = _T("legacy-test-passphrase");
  // Include NUL bytes and bytes which cannot be decoded as UTF-8.
  const uuid_array_t uuid = {
    0x00, 0x80, 0xff, 0x01, 0x34, 0x56, 0x42, 0x11,
    0x80, 0x82, 0x00, 0x9a, 0xbc, 0xde, 0xf0, 0x03
  };

  void TearDown() override
  {
    if (pws_os::FileExists(fname.c_str())) {
      EXPECT_TRUE(pws_os::DeleteAFile(fname.c_str()));
    }
  }
};

TEST_F(LegacyFileTest, V2PaddedFields)
{
  // The fixtures pad the V2 version marker with 'X' and 0xff, respectively.
  // Both also have an 'X'-padded title and a 0xff-padded entry password.
  for (const TCHAR *path : {_T("data/v2-ascii-padding.dat"), _T("data/v2-invalid-utf8-padding.dat")}) {
    SCOPED_TRACE(path);
    PWSAuxCore core;
    ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(path, passphrase));
    EXPECT_EQ(PWSfile::V20, core.GetReadFileVersion());
    ASSERT_EQ(1u, core.GetNumEntries());
    const CItemData &entry = core.GetEntryIter()->second;
    EXPECT_EQ(pws_os::CUUID(uuid), entry.GetUUID());
    EXPECT_EQ(_T("Title"), entry.GetTitle());
    EXPECT_EQ(_T("pw"), entry.GetPassword());
  }
}

TEST_F(LegacyFileTest, V2RoundTrip)
{
  CItemData entry;
  entry.SetUUID(pws_os::CUUID(uuid));
  entry.SetGroup(_T("abc"));
  entry.SetTitle(_T("12345678")); // exact block boundary
  entry.SetPassword(_T("123456789")); // spans two blocks
  entry.SetNotes(_T("note"));

  PWSfileV1V2 fw(fname, PWSfile::Write, PWSfile::V20);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(entry));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  PWSAuxCore core;
  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(fname, passphrase));
  EXPECT_EQ(PWSfile::V20, core.GetReadFileVersion());
  ASSERT_EQ(1u, core.GetNumEntries());
  const CItemData &read = core.GetEntryIter()->second;
  EXPECT_EQ(entry.GetUUID(), read.GetUUID());
  EXPECT_EQ(entry.GetGroup(), read.GetGroup());
  EXPECT_EQ(entry.GetTitle(), read.GetTitle());
  EXPECT_EQ(entry.GetUser(), read.GetUser());
  EXPECT_EQ(entry.GetPassword(), read.GetPassword());
  EXPECT_EQ(entry.GetNotes(), read.GetNotes());
}

TEST_F(LegacyFileTest, V2ReopenWithoutClose)
{
  // A second Open() without Close() must not leak the first cipher (run with ASan)
  CItemData entry;
  entry.SetUUID(pws_os::CUUID(uuid));
  entry.SetTitle(_T("title"));
  entry.SetPassword(_T("password"));

  PWSfileV1V2 fw(fname, PWSfile::Write, PWSfile::V20);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(entry));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  PWSfileV1V2 fr(fname, PWSfile::Read, PWSfile::V20);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  CItemData read;
  ASSERT_EQ(PWSfile::SUCCESS, fr.ReadRecord(read));
  EXPECT_EQ(entry.GetUUID(), read.GetUUID());
  EXPECT_EQ(entry.GetTitle(), read.GetTitle());
  EXPECT_EQ(entry.GetPassword(), read.GetPassword());
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(read));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(LegacyFileTest, V2FullDeviceHeaderWrite)
{
  // Exceed stdio buffering so the V2 header write fails inside Open(),
  // while the converted passphrase and header fields are held in memory
  // (run with ASan).
  if (!pws_os::FileExists(_T("/dev/full")))
    GTEST_SKIP() << "/dev/full not available";
  PWSfileHeader hdr;
  hdr.m_prefString = StringX(64 * 1024, _T('x'));
  PWSfileV1V2 fw(_T("/dev/full"), PWSfile::Write, PWSfile::V20);
  fw.SetHeader(hdr);
  EXPECT_ANY_THROW(fw.Open(passphrase));
}

TEST_F(LegacyFileTest, V2HistoricalHeader)
{
  // Original 2004 PasswordSafeLib test fixture from commit d905b5cf9.
  PWSAuxCore core;
  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(_T("data/w-v2.dat"), _T("w")));
  EXPECT_EQ(PWSfile::V20, core.GetReadFileVersion());
  EXPECT_EQ(4u, core.GetNumEntries());

  const struct {
    const TCHAR *uuid;
    const TCHAR *group;
    const TCHAR *title;
    const TCHAR *user;
  } entries[] = {
    {_T("e4f4aa30a4604182a8bc81374834c79e"), _T("a.b"), _T("Entry 1"), _T("Username 1")},
    {_T("19e4349f0cd14a4ead1fe36bb68e6ca2"), _T("a.b"), _T("Entry 2"), _T("")},
    {_T("4647056e157b415f8c3e7c4de69e1347"), _T("a.c"), _T("Entry 3"), _T("")},
    {_T("76de1c7fc3164caf9a0160cb24c39291"), _T(""), _T("Entry 4"), _T("Username 4")},
  };
  for (const auto &expected : entries) {
    SCOPED_TRACE(expected.title);
    const auto entry = core.Find(pws_os::CUUID(expected.uuid));
    ASSERT_NE(core.GetEntryEndIter(), entry);
    EXPECT_EQ(expected.group, entry->second.GetGroup());
    EXPECT_EQ(expected.title, entry->second.GetTitle());
    EXPECT_EQ(expected.user, entry->second.GetUser());
  }
}

TEST_F(LegacyFileTest, V17IgnoresFieldTypeAndPadding)
{
  // The fixture uses the ignored V1.7 type byte to tag its 'X'-padded name as UUID.
  PWSAuxCore core;
  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(_T("data/v17-padding.dat"), passphrase));
  EXPECT_EQ(PWSfile::V17, core.GetReadFileVersion());
  ASSERT_EQ(1u, core.GetNumEntries());
  const CItemData &entry = core.GetEntryIter()->second;
  EXPECT_NE(pws_os::CUUID::NullUUID(), entry.GetUUID());
  EXPECT_EQ(_T("name"), entry.GetTitle());
  EXPECT_EQ(_T("pw"), entry.GetPassword());
  EXPECT_TRUE(entry.GetNotes().empty());
}

TEST_F(LegacyFileTest, V17PasswordMatchingV2Version)
{
  // Both passwords match V2 version markers. The ordinary entry name keeps
  // the file classified as V1.7.
  for (const TCHAR *password : {_T("2.0"), _T("pre-2.0")}) {
    SCOPED_TRACE(password);
    CItemData entry;
    entry.SetName(_T("ordinary entry"), _T(""));
    entry.SetPassword(password);
    entry.SetNotes(_T("ordinary notes"));

    PWSfileV1V2 fw(fname, PWSfile::Write, PWSfile::V17);
    ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
    ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(entry));
    ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

    PWSAuxCore core;
    ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(fname, passphrase));
    EXPECT_EQ(PWSfile::V17, core.GetReadFileVersion());
    ASSERT_EQ(1u, core.GetNumEntries());
    const CItemData &read = core.GetEntryIter()->second;
    EXPECT_EQ(entry.GetTitle(), read.GetTitle());
    EXPECT_EQ(entry.GetPassword(), read.GetPassword());
    EXPECT_EQ(entry.GetNotes(), read.GetNotes());
  }
}

// V1.7 fields are read into a buffer that also holds the random padding of
// their last cipher block; it must not end up in the fields.
TEST_F(LegacyFileTest, V17FieldLengths)
{
  const size_t maxLength = 17;
  PWSfileV1V2 fw(fname, PWSfile::Write, PWSfile::V17);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  for (size_t n = 1; n <= maxLength; n++) {
    CItemData ci;
    ci.SetTitle(StringX(n, _T('t')));
    // The user field tells the length, so a garbled field can't change what's expected.
    ci.SetUser(std::to_wstring(n).c_str());
    ci.SetPassword(StringX(n, _T('p')));
    ci.SetNotes(StringX(n, _T('n')));
    ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  }
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  PWSAuxCore legacy;
  ASSERT_EQ(PWScore::SUCCESS, legacy.ReadFile(fname, passphrase));
  ASSERT_EQ(maxLength, legacy.GetNumEntries());
  std::set<size_t> lengths;
  for (auto iter = legacy.GetEntryIter(); iter != legacy.GetEntryEndIter(); iter++) {
    const CItemData &ci = iter->second;
    const std::wstring user = ci.GetUser().c_str();
    const size_t n = std::wcstoul(user.c_str(), nullptr, 10);
    ASSERT_EQ(std::to_wstring(n), user);
    lengths.insert(n);
    EXPECT_EQ(StringX(n, _T('t')), ci.GetTitle());
    EXPECT_EQ(StringX(n, _T('p')), ci.GetPassword());
    EXPECT_EQ(StringX(n, _T('n')), ci.GetNotes());
  }
  EXPECT_EQ(maxLength, lengths.size());
  EXPECT_EQ(1u, *lengths.begin());
  EXPECT_EQ(maxLength, *lengths.rbegin());
}

// A fixture for factoring common code across tests
class FileV3Test : public testing::Test
{
protected:
  FileV3Test(); // to init members
  CItemData smallItem, fullItem, item;
  PWScore core;
  void SetUp() override;
  void TearDown() override;

  const StringX passphrase;
  stringT fname;
  // members used to populate and test fullItem:
  const StringX title, password, user, notes, group;
  const StringX url, at, email, polname, symbols, runcmd;
  const time_t aTime, cTime, xTime, pmTime, rmTime;
  const int16 iDCA, iSDCA;
  const int32 kbs;
  time_t tVal;
  int16 iVal16;
  int32 iVal32;
};

FileV3Test::FileV3Test()
  : passphrase(_T("enchilada-sonol")), fname(_T("V3test.psafe3")),
    title(_T("a-title")), password(_T("b-password!?")),
    user(_T("C-UserR-ינור")), // non-English
    notes(_T("N is for notes\nwhich can span lines\r\nin several ways.")),
    group(_T("Groups.are.nested.by.dots")), url(_T("http://pwsafe.org/")),
    at(_T("\\u\\t\\t\\n\\p\\t\\n")), email(_T("joe@spammenot.com")),
    polname(_T("liberal")), symbols(_T("<-_+=@?>")), runcmd(_T("Run 4 your life")),
    aTime(1409901292), // time test was first added, from http://www.unixtimestamp.com/
    cTime(1409901293), xTime(1409901294), pmTime(1409901295), rmTime(1409901296),
    iDCA(3), iSDCA(8), kbs(0x12345678),
    tVal(0), iVal16(-1), iVal32(-1)
{}

void FileV3Test::SetUp()
{
  fullItem.CreateUUID();
  fullItem.SetTitle(title);
  fullItem.SetPassword(password);
  fullItem.SetUser(user);
  fullItem.SetNotes(notes);
  fullItem.SetGroup(group);
  fullItem.SetURL(url);
  fullItem.SetAutoType(at);
  fullItem.SetEmail(email);
  fullItem.SetPolicyName(polname);
  fullItem.SetSymbols(symbols);
  fullItem.SetRunCommand(runcmd);
  fullItem.SetATime(aTime);
  fullItem.SetCTime(cTime);
  fullItem.SetXTime(xTime);
  fullItem.SetPMTime(pmTime);
  fullItem.SetRMTime(rmTime);
  fullItem.SetDCA(iDCA);
  fullItem.SetShiftDCA(iSDCA);
  fullItem.SetKBShortcut(kbs);

  smallItem.CreateUUID();
  smallItem.SetTitle(_T("picollo"));
  smallItem.SetPassword(_T("tiny-passw"));
}

void FileV3Test::TearDown()
{
  // test file may or may not have been created
  if (pws_os::FileExists(fname)) {
    EXPECT_TRUE(pws_os::DeleteAFile(fname));
  }
}

// And now the tests...

TEST_F(FileV3Test, EmptyFile)
{
  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  // Try opening with wrong passphrase, check failure
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, fr.Open(_T("x")));

  // Now open with correct one, check emptiness
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV3Test, HeaderTest)
{
  // header is written when file's opened for write.
  PWSfileHeader hdr1;
  hdr1.m_prefString = _T("aPrefString");
  hdr1.m_whenlastsaved = 1413129351; // overwritten in Open()
  hdr1.m_whenpwdlastchanged = 1529684734;
  hdr1.m_lastsavedby = _T("aUser");
  hdr1.m_lastsavedon = _T("aMachine");
  hdr1.m_whatlastsaved = _T("PasswordSafe test framework");
  hdr1.m_DB_Name = fname.c_str();
  hdr1.m_DB_Description = _T("Test the header's persistency");
  hdr1.m_yubi_sk = new unsigned char[PWSfileHeader::YUBI_SK_LEN]{
    0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87, 0x78, 0x69,
    0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x0f, 0xa0, 0xb1, 0xc2, 0xd3};

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  fw.SetHeader(hdr1);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));

  hdr1 = fw.GetHeader(); // Some fields set by Open()
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));

  PWSfileHeader hdr2 = fr.GetHeader();
  // We need the following to read past the termination block!
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  ASSERT_EQ(hdr1, hdr2);
  // YubiKey SK survives the round trip, each header holding its own copy
  ASSERT_NE(nullptr, hdr2.m_yubi_sk);
  EXPECT_NE(hdr1.m_yubi_sk, hdr2.m_yubi_sk);
}

TEST_F(FileV3Test, HeaderDuplicateYubiSK)
{
  // Regression case: a repeated YubiKey SK header field leaked the previous
  // copy (run with ASan). The file must still open, with the last SK winning.
  // sk1's first byte isn't a hex digit, so as a HDR_PSWDPOLICIES field
  // it's read as a pre-3.28 YubiKey SK.
  const unsigned char sk1[PWSfileHeader::YUBI_SK_LEN] = {
    0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87, 0x78, 0x69,
    0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x0f, 0xa0, 0xb1, 0xc2, 0xd3};
  unsigned char sk2[PWSfileHeader::YUBI_SK_LEN];
  memcpy(sk2, sk1, sizeof(sk2));
  sk2[PWSfileHeader::YUBI_SK_LEN - 1] ^= 0xff;

  const struct {
    unsigned char type;
    const unsigned char *sk;
  } cases[] = {
    {PWSfile::HDR_YUBI_SK, sk1},
    {PWSfile::HDR_YUBI_SK, sk2},
    {PWSfile::HDR_PSWDPOLICIES, sk1},
    {PWSfile::HDR_PSWDPOLICIES, sk2},
  };

  for (size_t i = 0; i < NumberOf(cases); i++) {
    SCOPED_TRACE(i);
    PWSfileHeader hdr;
    ASSERT_TRUE(hdr.SetYubiSK(sk1, PWSfileHeader::YUBI_SK_LEN));

    PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
    fw.SetHeader(hdr);
    // The extra SK field is passed as an "unknown" header field, which
    // WriteHeader() then emits just before the regular HDR_YUBI_SK.
    fw.SetUnknownHeaderFields(UnknownFieldList{
      UnknownFieldEntry(cases[i].type, PWSfileHeader::YUBI_SK_LEN, cases[i].sk)});
    ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
    ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

    PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
    ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
    // The regular field, holding sk1, comes last
    const PWSfileHeader hdr1 = fr.GetHeader();
    ASSERT_NE(nullptr, hdr1.m_yubi_sk);
    EXPECT_EQ(0, memcmp(sk1, hdr1.m_yubi_sk, PWSfileHeader::YUBI_SK_LEN));
    // Close() verifies the HMAC, so read to the end first
    EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
    EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  }
}

TEST_F(FileV3Test, HeaderReadFailure)
{
  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  FILE *fp = pws_os::FOpen(fname, _T("rb"));
  ASSERT_NE(nullptr, fp);
  // Remove the encrypted HDR_END, terminal marker, and HMAC.
  const size_t suffixSize = 2 * TwoFish::BLOCKSIZE + SHA256::HASHLEN;
  const size_t fileLength = pws_os::fileLength(fp);
  ASSERT_GE(fileLength, suffixSize + 232); // Keep the V3 minimum file size.
  std::vector<unsigned char> header(fileLength - suffixSize);
  ASSERT_EQ(header.size(), fread(header.data(), 1, header.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));

  const char terminal[] = "PWS3-EOFPWS3-EOF";
  // EOF, a partial block, or a terminal marker before HDR_END must fail.
  for (size_t tailLength : {size_t(0), size_t(8), size_t(16)}) {
    SCOPED_TRACE(tailLength);
    fp = pws_os::FOpen(fname, _T("wb"));
    ASSERT_NE(nullptr, fp);
    ASSERT_EQ(header.size(), fwrite(header.data(), 1, header.size(), fp));
    ASSERT_EQ(tailLength, fwrite(terminal, 1, tailLength, fp));
    ASSERT_EQ(0, pws_os::FClose(fp));

    PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
    EXPECT_EQ(PWSfile::READ_FAIL, fr.Open(passphrase));
    EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  }
}

TEST_F(FileV3Test, InsertedBlockFailsDigest)
{
  // The HMAC covers field data only. A ciphertext block inserted in front
  // of a field doesn't decrypt to a valid field header; it must not be
  // silently skipped, since as the CBC IV of the next block it lets an
  // attacker without the key flip bits in that field's type byte.
  CItemData ci;
  ci.CreateUUID();
  ci.SetTitle(_T("picollo"));
  ci.SetPassword(_T("tiny-passw"));
  ci.SetNotes(_T("0123456789abcdef")); // >= 16 bytes, so it can pass as a UUID

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  FILE *fp = pws_os::FOpen(fname, _T("rb"));
  ASSERT_NE(nullptr, fp);
  const size_t fileLength = pws_os::fileLength(fp);
  std::vector<unsigned char> contents(fileLength);
  ASSERT_EQ(contents.size(), fread(contents.data(), 1, contents.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));

  // From the end: HMAC, terminal marker, END field, then the two-block
  // NOTES field, which is what we cut the record at.
  const size_t BS = TwoFish::BLOCKSIZE;
  ASSERT_GT(fileLength, SHA256::HASHLEN + 5 * BS);
  const size_t notesPos = fileLength - SHA256::HASHLEN - 2 * BS - 2 * BS;
  // A copy of the preceding block, with the type byte of the next block
  // re-typed from NOTES to UUID through the IV.
  std::vector<unsigned char> block(contents.begin() + notesPos - BS,
                                   contents.begin() + notesPos);
  block[sizeof(int32)] ^= CItemData::NOTES ^ CItemData::UUID;
  contents.insert(contents.begin() + notesPos, block.begin(), block.end());

  fp = pws_os::FOpen(fname, _T("wb"));
  ASSERT_NE(nullptr, fp);
  ASSERT_EQ(contents.size(), fwrite(contents.data(), 1, contents.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  // Read through to the end as PWScore::ReadFile() does, then the
  // integrity check must fail whatever records came out of it.
  int status;
  int emergencyExit = 16;
  do {
    status = fr.ReadRecord(item);
  } while (status == PWSfile::SUCCESS && --emergencyExit > 0);
  EXPECT_EQ(PWSfile::END_OF_FILE, status);
  EXPECT_EQ(PWSfile::BAD_DIGEST, fr.Close());
}

TEST_F(FileV3Test, ItemTest)
{
  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(fullItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(smallItem, item);
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(fullItem, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV3Test, CustomFieldsTest)
{
  CItemData ci;
  ci.CreateUUID();
  ci.SetTitle(_T("custom fields"));
  ci.SetPassword(_T("possible"));

  CustomFieldList fields;
  CustomField ssid;
  ssid.SetName(_T("WiFi SSID"));
  ssid.SetValue(_T("Test"));
  fields.push_back(ssid);

  CustomField pw;
  pw.SetName(_T("WiFi Password"));
  pw.SetValue(_T("bobsyouruncle"));
  pw.SetSensitive(true);
  pw.SetProperty(0x04, _T("extra"));
  fields.push_back(pw);

  ci.SetCustomFields(fields);
  const StringX raw_fields = ci.GetCustomFieldsRaw();

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(ci, item);
  EXPECT_EQ(raw_fields, item.GetCustomFieldsRaw());
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV3Test, UnknownPersistencyTest)
{
  CItemData d1;
  d1.CreateUUID();
  d1.SetTitle(_T("future"));
  d1.SetPassword(_T("possible"));
  unsigned char uv[] = {55, 42, 78, 30, 16, 93};
  d1.SetUnknownField(CItemData::UNKNOWN_TESTING, sizeof(uv), uv);

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(d1));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(d1, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

namespace {
  class TestAsker : public Asker {
  public:
    explicit TestAsker(bool answer) : m_answer(answer) {}
    bool operator()(const stringT &) override { m_asked++; return m_answer; }
    bool operator()(const stringT &, const stringT &) override { m_asked++; return m_answer; }
    int m_asked = 0;
  private:
    bool m_answer;
  };
}

TEST_F(FileV3Test, BadFilterKeepOrDiscard)
{
#if defined(USE_XML_LIBRARY) && (defined(_WIN32) || USE_XML_LIBRARY != MSXML)
  // Without the schema the filters are always kept, without asking
  if (!pws_os::FileExists(PWSdirs::GetXMLDir() + PWSFilters::schema_filename))
    GTEST_SKIP() << "Filter schema not found";
#endif
  // Simulate a stored filter that the current version can't parse
  const char badXML[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><filters version=\"1\"><bogus/>";
  UnknownFieldList uhfl;
  uhfl.push_back(UnknownFieldEntry(PWSfileV3::HDR_FILTERS, sizeof(badXML) - 1,
                                   reinterpret_cast<const unsigned char *>(badXML)));

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  fw.SetUnknownHeaderFields(uhfl);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  // User says keep: carried over to the next save as an unknown header field.
  // User says don't keep: dropped.
  for (bool keep : {true, false}) {
    SCOPED_TRACE(keep);
    TestAsker asker(keep);
    PWSfile::VERSION version = PWSfile::V30;
    int status;
    std::unique_ptr<PWSfile> fr(PWSfile::MakePWSfile(fname.c_str(), passphrase, version,
                                                     PWSfile::Read, status, &asker));
    ASSERT_NE(nullptr, fr);
    ASSERT_EQ(PWSfile::SUCCESS, fr->Open(passphrase));
    EXPECT_EQ(PWSfile::END_OF_FILE, fr->ReadRecord(item));
    EXPECT_EQ(PWSfile::SUCCESS, fr->Close());

    EXPECT_EQ(1, asker.m_asked);
    fr->GetUnknownHeaderFields(uhfl);
    EXPECT_EQ(keep ? 1u : 0u, uhfl.size());
  }
}

TEST_F(FileV3Test, FilterWillExpireDays)
{
#if defined(USE_XML_LIBRARY) && (defined(_WIN32) || USE_XML_LIBRARY != MSXML)
  // Without the schema the filters are read as an unknown header field
  if (!pws_os::FileExists(PWSdirs::GetXMLDir() + PWSFilters::schema_filename))
    GTEST_SKIP() << "Filter schema not found";
#endif
  // "Password will expire within 10 days": the days are in fnum1
  st_FilterRow row;
  row.bFilterComplete = true;
  row.ftype = FT_PASSWORD;
  row.mtype = PWSMatch::MT_PASSWORD;
  row.rule = PWSMatch::MR_WILLEXPIRE;
  row.ltype = LC_OR;
  row.fnum1 = 10;
  st_filters filter;
  filter.fname = _T("Expiring");
  filter.num_Mactive = 1;
  filter.vMfldata.push_back(row);
  PWSFilters filters;
  filters.insert(PWSFilters::Pair(st_Filterkey{FPOOL_DATABASE, filter.fname}, filter));

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  fw.SetDBFilters(filters);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());

  const PWSFilters *read = fr.GetDBFilters();
  ASSERT_EQ(1u, read->size());
  const st_filters &readFilter = read->begin()->second;
  ASSERT_EQ(1u, readFilter.vMfldata.size());
  EXPECT_EQ(PWSMatch::MR_WILLEXPIRE, readFilter.vMfldata[0].rule);
  EXPECT_EQ(10, readFilter.vMfldata[0].fnum1);
}

TEST_F(FileV3Test, AliasAndShortcutToSameBase)
{
  // An entry can't be the base of both aliases and shortcuts, but a file from
  // elsewhere may have it. Aliases are added first when reading, so the shortcut
  // is invalid: it must be dropped, not the base
  CItemData base, alias, shortcut;
  base.CreateUUID();
  base.SetTitle(_T("Base"));
  base.SetPassword(_T("secret"));
  alias.CreateUUID();
  alias.SetTitle(_T("MyAlias"));
  alias.SetAlias();
  alias.SetBaseUUID(base.GetUUID());
  shortcut.CreateUUID();
  shortcut.SetTitle(_T("MyShortcut"));
  shortcut.SetShortcut();
  shortcut.SetBaseUUID(base.GetUUID());

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(base));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(alias));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(shortcut));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(fname.c_str(), passphrase));
  auto iter = core.Find(base.GetUUID());
  ASSERT_NE(iter, core.GetEntryEndIter());
  EXPECT_TRUE(iter->second.IsAliasBase());
  EXPECT_EQ(iter->second.GetPassword(), _T("secret"));
  iter = core.Find(alias.GetUUID());
  ASSERT_NE(iter, core.GetEntryEndIter());
  EXPECT_TRUE(iter->second.IsAlias());
  EXPECT_EQ(core.Find(shortcut.GetUUID()), core.GetEntryEndIter());
  EXPECT_EQ(core.GetNumEntries(), 2u);
}

TEST_F(FileV3Test, AttachmentTest)
{
  int attSizes[] = {0, 1, 8, 15, 16, 17, 32, 48 };
  std::vector<CItemData> cItems;

  for (auto attSize : attSizes)
  {
    CItemData ci;
    ci.CreateUUID();
    auto t = _T("future") + std::to_wstring(attSize);
    ci.SetTitle(t.c_str());
    ci.SetPassword(_T("possible"));
    ci.SetAttMediaType(_T("image/png"));
    std::vector<unsigned char> buf(attSize, static_cast<unsigned char>(attSize));
    ci.SetAttContent(buf.data(), buf.size());
    cItems.push_back(ci);
  }

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));

  for (auto ci : cItems)
  {
    EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  }

  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));


  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));

  for (auto ci : cItems)
  {
    EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
    EXPECT_EQ(ci, item);
  }

  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV3Test, V4Extension)
{
  stringT fname4(_T("V3test.psafe4"));

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  // Change extension to psafe4
  ASSERT_EQ(0, std::rename("V3test.psafe3", "V3test.psafe4"));

  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.ReadFile(fname4.c_str(), L"WrongPassword", true));
  EXPECT_EQ(PWSfile::SUCCESS, core.ReadFile(fname4.c_str(), passphrase, true));

  ASSERT_EQ(0, std::rename("V3test.psafe4", "V3test.psafe3"));
}

TEST_F(FileV3Test, PasskeyTest)
{
  CItemData ci;
  ci.CreateUUID();
  ci.SetTitle(_T("passkey"));
  ci.SetPassword(_T("possible"));
  ci.SetPasskeyCredentialID(VectorX<unsigned char>(64,1));
  ci.SetPasskeyRelyingPartyID(_T("relying party"));
  ci.SetPasskeyUserHandle(VectorX<unsigned char>(32,2));
  ci.SetPasskeyAlgorithmID(123);
  ci.SetPasskeySignCount(456);
  ci.SetPasskeyPrivateKey(VectorX<unsigned char>(512,3));

  PWSfileV3 fw(fname.c_str(), PWSfile::Write, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));


  PWSfileV3 fr(fname.c_str(), PWSfile::Read, PWSfile::V30);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(ci, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV3Test, SaveMarksDBClean)
{
  core.SetCurFile(fname.c_str());
  core.NewFile(passphrase);

  core.Execute(AddEntryCommand::Create(&core, smallItem));
  EXPECT_TRUE(core.HasDBChanged());

  ASSERT_EQ(PWSfile::SUCCESS, core.WriteCurFile());
  EXPECT_FALSE(core.HasDBChanged());

  // A change after the save makes the DB dirty again...
  CItemData edited(smallItem);
  edited.SetTitle(_T("piccolo"));
  core.Execute(EditEntryCommand::Create(&core, smallItem, edited));
  EXPECT_TRUE(core.HasDBChanged());

  // ...undoing back to the save point makes it clean...
  core.Undo();
  EXPECT_FALSE(core.HasDBChanged());

  // ...and undoing past the save point makes it dirty
  core.Undo();
  EXPECT_TRUE(core.HasDBChanged());

  core.Redo();
  EXPECT_FALSE(core.HasDBChanged());
  core.Redo();
  EXPECT_TRUE(core.HasDBChanged());
}

// Exercise the core's live RUE list independently of its saved header snapshot.
class RUEListTest : public FileV3Test,
                    public testing::WithParamInterface<PWSfile::VERSION>
{
protected:
  void SetUp() override
  {
    FileV3Test::SetUp();
    core.NewFile(passphrase);
    fullItem.SetPolicyName(_T(""));
    item = smallItem;
    item.CreateUUID();
    item.SetTitle(_T("third entry"));
    for (const CItemData *ci : {&smallItem, &fullItem, &item})
      core.Execute(AddEntryCommand::Create(&core, *ci));

    initial = {smallItem.GetUUID(), fullItem.GetUUID()};
    changed = {fullItem.GetUUID(), smallItem.GetUUID()};
    core.SetRUEList(initial);
    ASSERT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), GetParam()));
    ASSERT_FALSE(core.HasRUEListChanged());
  }

  void TearDown() override
  {
    FileV3Test::TearDown();
    if (pws_os::FileExists(exportName)) {
      EXPECT_TRUE(pws_os::DeleteAFile(exportName));
    }
  }

  UUIDList initial, changed;
  const stringT exportName = _T("RUE-export.dat");
};

TEST_P(RUEListTest, DetectsModifiedListsAndReverts)
{
  const PWSfileHeader savedHeader = core.GetHeader();
  core.SetRUEList(initial);
  EXPECT_FALSE(core.HasRUEListChanged());

  const UUIDList modifications[] = {
    {smallItem.GetUUID(), fullItem.GetUUID(), item.GetUUID()}, // addition
    {smallItem.GetUUID()},                                    // removal
    {smallItem.GetUUID(), item.GetUUID()},                    // replacement
    changed,                                                 // reordering
    {}                                                       // clearing
  };
  for (const UUIDList &rue : modifications) {
    SCOPED_TRACE(rue.size());
    core.SetRUEList(rue);
    EXPECT_EQ(rue, core.GetRUEList());
    EXPECT_TRUE(core.HasRUEListChanged());
    EXPECT_EQ(savedHeader, core.GetHeader());
    core.SetRUEList(initial);
    EXPECT_FALSE(core.HasRUEListChanged());
  }
}

TEST_P(RUEListTest, SuccessfulSaveAndReadResetBaseline)
{
  core.SetRUEList(changed);
  EXPECT_TRUE(core.HasRUEListChanged());
  ASSERT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), GetParam()));
  EXPECT_EQ(changed, core.GetHeader().m_RUEList);
  EXPECT_EQ(changed, core.GetRUEList());
  EXPECT_FALSE(core.HasRUEListChanged());

  PWSAuxCore reread;
  ASSERT_EQ(PWSfile::SUCCESS, reread.ReadFile(fname.c_str(), passphrase));
  EXPECT_EQ(GetParam(), reread.GetReadFileVersion());
  EXPECT_EQ(changed, reread.GetRUEList());
  EXPECT_FALSE(reread.HasRUEListChanged());

  // Both the save and the read must establish the new baseline.
  for (PWScore *pcore : {&core, static_cast<PWScore *>(&reread)}) {
    pcore->SetRUEList(initial);
    EXPECT_TRUE(pcore->HasRUEListChanged());
    pcore->SetRUEList(changed);
    EXPECT_FALSE(pcore->HasRUEListChanged());
  }
}

TEST_P(RUEListTest, FailedOpenPreservesHeaderAndBaseline)
{
  const PWSfileHeader savedHeader = core.GetHeader();
  // fname is an existing regular file, so it cannot be a directory, even as root.
  const StringX badName = StringX(fname.c_str()) + _T("/child");
  for (PWSfile::VERSION version :
       {PWSfile::V17, PWSfile::V20, PWSfile::V30, PWSfile::V40}) {
    SCOPED_TRACE(version);
    core.SetRUEList(changed);
    EXPECT_TRUE(core.HasRUEListChanged());
    EXPECT_EQ(PWSfile::CANT_OPEN_FILE, core.WriteFile(badName, version, false));
    EXPECT_EQ(savedHeader, core.GetHeader());
    EXPECT_EQ(GetParam(), core.GetReadFileVersion());
    EXPECT_EQ(changed, core.GetRUEList());
    EXPECT_TRUE(core.HasRUEListChanged());
    core.SetRUEList(initial);
    EXPECT_FALSE(core.HasRUEListChanged());
  }
}

TEST_P(RUEListTest, OlderExportPreservesHeaderAndBaseline)
{
  const PWSfileHeader savedHeader = core.GetHeader();
  for (PWSfile::VERSION version : {PWSfile::V17, PWSfile::V20, PWSfile::V30}) {
    if (version >= GetParam())
      continue;
    SCOPED_TRACE(version);
    core.SetRUEList(changed);
    ASSERT_EQ(PWSfile::SUCCESS, core.WriteFile(exportName.c_str(), version, false));
    EXPECT_EQ(savedHeader, core.GetHeader());
    EXPECT_EQ(GetParam(), core.GetReadFileVersion());
    EXPECT_EQ(changed, core.GetRUEList());
    EXPECT_TRUE(core.HasRUEListChanged());
    core.SetRUEList(initial);
    EXPECT_FALSE(core.HasRUEListChanged());
  }
}

TEST_P(RUEListTest, LegacyFormatsAndUpgradesRespectVersionGuard)
{
  for (PWSfile::VERSION version : {PWSfile::V17, PWSfile::V20}) {
    SCOPED_TRACE(version);
    ASSERT_EQ(PWSfile::SUCCESS,
              core.WriteFile(exportName.c_str(), PWSfile::V17, false));
    // Establish the legacy version via a V17 read and, for V20, an upgrade.
    PWSAuxCore legacy;
    ASSERT_EQ(PWSfile::SUCCESS, legacy.ReadFile(exportName.c_str(), passphrase));
    ASSERT_EQ(PWSfile::V17, legacy.GetReadFileVersion());
    if (version == PWSfile::V20) {
      ASSERT_EQ(PWSfile::SUCCESS, legacy.WriteFile(exportName.c_str(), version, false));
    }
    ASSERT_EQ(version, legacy.GetReadFileVersion());
    EXPECT_TRUE(legacy.GetRUEList().empty());
    EXPECT_FALSE(legacy.HasRUEListChanged());
    const PWSfileHeader savedHeader = legacy.GetHeader();
    ASSERT_GT(legacy.GetNumEntries(), 0u);
    // V17 assigns new entry UUIDs on read.
    const UUIDList legacyRUE{legacy.GetEntryIter()->first};
    legacy.SetRUEList(legacyRUE);
    EXPECT_FALSE(legacy.HasRUEListChanged());

    const StringX badName = StringX(fname.c_str()) + _T("/child");
    EXPECT_EQ(PWSfile::CANT_OPEN_FILE, legacy.WriteFile(badName, GetParam(), false));
    EXPECT_EQ(savedHeader, legacy.GetHeader());
    EXPECT_EQ(version, legacy.GetReadFileVersion());
    EXPECT_EQ(legacyRUE, legacy.GetRUEList());
    EXPECT_FALSE(legacy.HasRUEListChanged());

    ASSERT_EQ(PWSfile::SUCCESS, legacy.WriteFile(exportName.c_str(), GetParam()));
    EXPECT_EQ(GetParam(), legacy.GetReadFileVersion());
    EXPECT_EQ(legacyRUE, legacy.GetHeader().m_RUEList);
    EXPECT_FALSE(legacy.HasRUEListChanged());
    legacy.SetRUEList({});
    EXPECT_TRUE(legacy.HasRUEListChanged());
    legacy.SetRUEList(legacyRUE);
    EXPECT_FALSE(legacy.HasRUEListChanged());
  }
}

TEST_P(RUEListTest, FullDeviceWritePreservesHeaderAndBaseline)
{
  // Exceed stdio buffering to exercise a write error before successful Close().
  if (!pws_os::FileExists(_T("/dev/full")))
    GTEST_SKIP() << "/dev/full not available";
  CItemData largeItem(smallItem);
  largeItem.SetNotes(StringX(64 * 1024, _T('x')));
  core.Execute(EditEntryCommand::Create(&core, smallItem, largeItem));
  const PWSfileHeader savedHeader = core.GetHeader();
  core.SetRUEList(changed);
  EXPECT_EQ(PWScore::FAILURE, core.WriteFile(_T("/dev/full"), GetParam(), false));
  EXPECT_EQ(savedHeader, core.GetHeader());
  EXPECT_EQ(GetParam(), core.GetReadFileVersion());
  EXPECT_EQ(changed, core.GetRUEList());
  EXPECT_TRUE(core.HasRUEListChanged());
  core.SetRUEList(initial);
  EXPECT_FALSE(core.HasRUEListChanged());
}

#ifdef __linux__
TEST_P(RUEListTest, CloseFailurePreservesHeaderAndBaseline)
{
  const PWSfileHeader savedHeader = core.GetHeader();
  core.SetRUEList(changed);
  // Writes to /dev/null succeed, but fsync in FFlushAndClose fails on Linux.
  EXPECT_EQ(PWScore::FAILURE, core.WriteFile(_T("/dev/null"), GetParam(), false));
  EXPECT_EQ(savedHeader, core.GetHeader());
  EXPECT_EQ(GetParam(), core.GetReadFileVersion());
  EXPECT_EQ(changed, core.GetRUEList());
  EXPECT_TRUE(core.HasRUEListChanged());
  core.SetRUEList(initial);
  EXPECT_FALSE(core.HasRUEListChanged());
}
#endif

INSTANTIATE_TEST_SUITE_P(FileVersions, RUEListTest,
                        testing::Values(PWSfile::V30, PWSfile::V40));

class PasswordHistoryFileTest : public FileV3Test,
                                public testing::WithParamInterface<PWSfile::VERSION>
{};

TEST_P(PasswordHistoryFileTest, UnicodeHistorySurvivesOpenAndSave)
{
  const struct {
    const wchar_t *title;
    const wchar_t *history;
    bool undecodable;
    pws_os::CUUID uuid{};
  } entries[] = {
    {L"Scalar lengths", L"10202600000000003A\U0001f34eB600000010010FifteenMoreChars", false},
    {L"UTF-16 lengths", L"10202600000000004A\U0001f34eB600000010010FifteenMoreChars", false},
    {L"Incomplete history", L"10202600000000004A\U0001f34eB600000010010FifteenMoreChar", true},
  };
  const auto &incomplete = entries[2];
  const StringX updatedNotes(L"An unrelated edit");

  core.NewFile(passphrase);
  for (const auto &expected : entries) {
    CItemData ci;
    ci.SetUUID(expected.uuid);
    ci.SetTitle(expected.title);
    ci.SetPassword(password);
    ci.SetPWHistory(expected.history);
    core.Execute(AddEntryCommand::Create(&core, ci));
  }
  ASSERT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), GetParam()));

  for (const bool afterSave : {false, true}) {
    SCOPED_TRACE(afterSave);
    PWSAuxCore loaded;
    ASSERT_EQ(PWScore::SUCCESS, loaded.ReadFile(fname.c_str(), passphrase, true));
    EXPECT_EQ(GetParam(), loaded.GetReadFileVersion());
    ASSERT_EQ(3u, loaded.GetNumEntries());

    for (const auto &expected : entries) {
      SCOPED_TRACE(expected.title);
      const auto found = loaded.Find(expected.uuid);
      ASSERT_NE(loaded.GetEntryEndIter(), found);
      EXPECT_EQ(StringX(expected.history), found->second.GetPWHistory());
      const PWHistList history(found->second.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
      EXPECT_EQ(expected.undecodable, history.hasUndecodedHistory());
      if (!expected.undecodable) {
        ASSERT_EQ(2u, history.size());
        EXPECT_EQ(L"A\U0001f34eB", history[0].password);
        EXPECT_EQ(L"FifteenMoreChars", history[1].password);
      }
    }

    const CItemData &readItem = loaded.Find(incomplete.uuid)->second;
    if (afterSave) {
      EXPECT_EQ(updatedNotes, readItem.GetNotes());
    } else {
      CItemData edited(readItem);
      edited.SetNotes(updatedNotes);
      loaded.Execute(EditEntryCommand::Create(&loaded, readItem, edited));
      ASSERT_EQ(PWSfile::SUCCESS, loaded.WriteFile(fname.c_str(), GetParam()));
    }
  }
}

INSTANTIATE_TEST_SUITE_P(FileVersions, PasswordHistoryFileTest,
                         testing::Values(PWSfile::V30, PWSfile::V40));
