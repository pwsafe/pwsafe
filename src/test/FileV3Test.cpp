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
#include "core/Util.h"
#include "os/file.h"
#include "core/PWScore.h"
#include "core/PWSdirs.h"
#include "core/PWSFilters.h"
#include "core/XML/XMLDefs.h"
#include <cstdio>
#include <memory>
#include <vector>

#include "gtest/gtest.h"

// A legacy writer with explicit CBC padding for deterministic regression tests.
class PaddedLegacyWriter : public PWSfileV1V2
{
public:
  using PWSfileV1V2::PWSfileV1V2;

  size_t WritePaddedField(unsigned char type,
                          const unsigned char (&bytes)[BlowFish::BLOCKSIZE],
                          size_t length)
  {
    const unsigned char *data = bytes;
    const size_t n = _writecbc1st(m_fd, &data, &length, type, m_fish, m_IV);
    return n + _writecbcRest(m_fd, bytes, sizeof(bytes), m_fish, m_IV);
  }
};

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
  // Write a V2 format description record in the V17 layout. Both valid
  // ASCII and invalid UTF-8 padding must be ignored, not decoded as text.
  for (unsigned char padding : {static_cast<unsigned char>('X'), static_cast<unsigned char>(0xff)}) {
    SCOPED_TRACE(static_cast<int>(padding));
    PaddedLegacyWriter fw(fname, PWSfile::Write, PWSfile::V17);
    ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
    const unsigned char marker[BlowFish::BLOCKSIZE] = {
      '2', '.', '0', padding, padding, padding, padding, padding
    };
    ASSERT_GT(fw.WriteField(0, _T("!!!Version 2 File Format!!!")), 0u);
    ASSERT_EQ(2 * BlowFish::BLOCKSIZE, fw.WritePaddedField(CItemData::PASSWORD, marker, 3));
    ASSERT_GT(fw.WriteField(CItemData::NOTES, _T("")), 0u);

    fw.SetCurVersion(PWSfile::V20);
    const unsigned char title[BlowFish::BLOCKSIZE] = {'T', 'i', 't', 'l', 'e', 'X', 'X', 'X'};
    const unsigned char password[BlowFish::BLOCKSIZE] = {'p', 'w', 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    ASSERT_GT(fw.WriteField(CItemData::UUID, uuid, sizeof(uuid)), 0u);
    ASSERT_EQ(2 * BlowFish::BLOCKSIZE, fw.WritePaddedField(CItemData::TITLE, title, 5));
    ASSERT_EQ(2 * BlowFish::BLOCKSIZE, fw.WritePaddedField(CItemData::PASSWORD, password, 2));
    ASSERT_GT(fw.WriteField(CItemData::END, _T("")), 0u);
    ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

    PWSAuxCore core;
    ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(fname, passphrase));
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

TEST_F(LegacyFileTest, V2HistoricalHeader)
{
  // Original 2004 PasswordSafeLib test fixture from commit d905b5cf9.
  PWSAuxCore core;
  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(_T("data/w-v2.dat"), _T("w")));
  EXPECT_EQ(PWSfile::V20, core.GetReadFileVersion());
  EXPECT_EQ(4u, core.GetNumEntries());
}

TEST_F(LegacyFileTest, V17IgnoresFieldTypeAndPadding)
{
  // The type byte was unused in V1.7; a value equal to UUID must not
  // cause the title to be interpreted as binary.
  PaddedLegacyWriter fw(fname, PWSfile::Write, PWSfile::V17);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  const unsigned char name[BlowFish::BLOCKSIZE] = {'n', 'a', 'm', 'e', 'X', 'X', 'X', 'X'};
  const unsigned char password[BlowFish::BLOCKSIZE] = {'p', 'w', 'X', 'X', 'X', 'X', 'X', 'X'};
  ASSERT_EQ(2 * BlowFish::BLOCKSIZE, fw.WritePaddedField(CItemData::UUID, name, 4));
  ASSERT_EQ(2 * BlowFish::BLOCKSIZE, fw.WritePaddedField(CItemData::PASSWORD, password, 2));
  ASSERT_GT(fw.WriteField(CItemData::NOTES, _T("")), 0u);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  PWSAuxCore core;
  ASSERT_EQ(PWScore::SUCCESS, core.ReadFile(fname, passphrase));
  EXPECT_EQ(PWSfile::V17, core.GetReadFileVersion());
  ASSERT_EQ(1u, core.GetNumEntries());
  const CItemData &entry = core.GetEntryIter()->second;
  EXPECT_EQ(_T("name"), entry.GetTitle());
  EXPECT_EQ(_T("pw"), entry.GetPassword());
  EXPECT_TRUE(entry.GetNotes().empty());
}

TEST_F(LegacyFileTest, V17PasswordMatchingV2Version)
{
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
  // Get core to delete any existing commands
  core.ClearCommands();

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
