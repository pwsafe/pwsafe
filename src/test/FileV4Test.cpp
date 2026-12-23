/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// FileV4Test.cpp: Unit test for V4 file format

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "core/PWSfileV4.h"
#include "core/PWScore.h"
#include "core/PWSdirs.h"
#include "core/PWSFilters.h"
#include "core/PWSLog.h"
#include "core/XML/XMLDefs.h"

#include "os/file.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "gtest/gtest.h"

// Positioning helpers for exercising file boundaries without large allocations.
class SeekableFileV4 : public PWSfileV4
{
public:
  SeekableFileV4(const StringX &filename, RWmode mode = Read)
    : PWSfileV4(filename, mode, V40) {}

  ~SeekableFileV4() override { PWSfileV4::Close(); }

  bool Seek(int64 offset)
  {
#ifdef _WIN32
    return _fseeki64(m_fd, offset, SEEK_SET) == 0;
#else
    return fseeko(m_fd, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
  }
};

// A fixture for factoring common code across tests
class FileV4Test : public testing::Test
{
protected:
  FileV4Test(); // to init members
  PWSfileHeader hdr;
  CItemData smallItem, fullItem, item;
  CItemAtt attItem, attItem15, attItem16, attItem17;
  PWScore core;
  void SetUp() override;
  void TearDown() override;

  const StringX passphrase;
  stringT fname;
  // members used to populate and test fullItem:
  const StringX title, password, user, notes, group;
  const StringX url, at, email, symbols, runcmd;
  const time_t aTime, cTime, xTime, pmTime, rmTime;
  const int16 iDCA, iSDCA;
  time_t tVal;
  int16 iVal16;
  int32 iVal32;
};

FileV4Test::FileV4Test()
  : passphrase(_T("enchilada-sonol")), fname(_T("V4test.psafe4")),
    title(_T("a-title")), password(_T("b-password!?")),
    user(_T("C-UserR-ינור")), // non-English
    notes(_T("N is for notes\nwhich can span lines\r\nin several ways.")),
    group(_T("Groups.are.nested.by.dots")), url(_T("http://pwsafe.org/")),
    at(_T("\\u\\t\\t\\n\\p\\t\\n")), email(_T("joe@spammenot.com")),
    symbols(_T("<-_+=@?>")), runcmd(_T("Run 4 your life")),
    aTime(1409901292), // time test was first added, from http://www.unixtimestamp.com/
    cTime(1409901293), xTime(1409901294), pmTime(1409901295), rmTime(1409901296),
    iDCA(3), iSDCA(8),
    tVal(0), iVal16(-1), iVal32(-1)
{}

void FileV4Test::SetUp()
{
  hdr.m_prefString = _T("aPrefString");
  hdr.m_whenlastsaved = 1413129351; // overwritten in Open()
  hdr.m_lastsavedby = _T("aUser");
  hdr.m_lastsavedon = _T("aMachine");
  hdr.m_whatlastsaved = _T("PasswordSafe test framework");
  hdr.m_DB_Name = fname.c_str();
  hdr.m_DB_Description = _T("Test the header's persistency");

  fullItem.CreateUUID();
  fullItem.SetTitle(title);
  fullItem.SetPassword(password);
  fullItem.SetUser(user);
  fullItem.SetNotes(notes);
  fullItem.SetGroup(group);
  fullItem.SetURL(url);
  fullItem.SetAutoType(at);
  fullItem.SetEmail(email);
  fullItem.SetSymbols(symbols);
  fullItem.SetRunCommand(runcmd);
  fullItem.SetATime(aTime);
  fullItem.SetCTime(cTime);
  fullItem.SetXTime(xTime);
  fullItem.SetPMTime(pmTime);
  fullItem.SetRMTime(rmTime);
  fullItem.SetDCA(iDCA);
  fullItem.SetShiftDCA(iSDCA);

  smallItem.CreateUUID();
  smallItem.SetTitle(_T("picollo"));
  smallItem.SetPassword(_T("tiny-passw"));

  attItem.CreateUUID();
  attItem.SetTitle(L"I'm an attachment");
  const stringT testAttFile(L"data/image1.jpg");
  int status = attItem.Import(testAttFile);
  ASSERT_EQ(PWSfile::SUCCESS, status);

  // Attachments with size = block size - 1, block size, block size + 1
  attItem15.CreateUUID();
  attItem15.SetFileCTime(123);
  attItem15.SetMediaType(L"text/plain");
  attItem15.SetContent((const unsigned char*)"0123456789abcde", 15);
  attItem16.CreateUUID();
  attItem16.SetFileCTime(456);
  attItem16.SetMediaType(L"text/plain");
  attItem16.SetContent((const unsigned char *) "0123456789abcdef", 16);
  attItem17.CreateUUID();
  attItem17.SetFileCTime(789);
  attItem17.SetMediaType(L"text/plain");
  attItem17.SetContent((const unsigned char*)"0123456789abcdefg", 17);
}

void FileV4Test::TearDown()
{
  // test file may or may not have been created
  if (pws_os::FileExists(fname)) {
    EXPECT_TRUE(pws_os::DeleteAFile(fname));
  }
}

// And now the tests...

TEST_F(FileV4Test, EmptyFile)
{
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  // Try opening with wrong passphrasse, check failure
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, fr.Open(_T("x")));

  // Now open with correct one, check emptiness
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST(FileOffsetTest, AttachmentOffsetSurvivesCopies)
{
  const int64 offset = (int64(1) << 32) + 7;
  CItemAtt original;
  original.SetOffset(offset);
  EXPECT_EQ(offset, original.GetOffset());
  CItemAtt copy(original), assigned;
  assigned = original;
  EXPECT_EQ(offset, copy.GetOffset());
  EXPECT_EQ(offset, assigned.GetOffset());
}

TEST_F(FileV4Test, LargeFileOffsets)
{
  SeekableFileV4 fw(fname.c_str(), PWSfile::Write);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  const int64 savedOffset = fw.GetOffset();

  // Exercise the wide position query without violating the read-mode invariant.
  // Seeking alone does not allocate disk space or write a multi-gigabyte file.
  const int64 offsets[] = {(int64(1) << 31) + 3, (int64(1) << 32) + 7};
  for (const int64 offset : offsets) {
    ASSERT_TRUE(fw.Seek(offset));
    EXPECT_EQ(offset, fw.GetOffset());
  }
  ASSERT_TRUE(fw.Seek(savedOffset));
  EXPECT_EQ(PWSfile::SUCCESS, fw.Close());
}

TEST_F(FileV4Test, RecordReadBeyondEffectiveEnd)
{
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  SeekableFileV4 fr(fname.c_str());
  EXPECT_EQ(-1, fr.GetOffset());
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  const int64 effectiveEnd = fr.GetOffset(); // Empty database: only HMAC remains.
  CItemAtt att;
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(att));

  // Positions past the record data remain within the physical file.
  const int64 offsets[] = {
    effectiveEnd + 1, effectiveEnd + SHA256::HASHLEN
  };
  for (const int64 offset : offsets) {
    ASSERT_TRUE(fr.Seek(offset));
    EXPECT_EQ(PWSfile::READ_FAIL, fr.ReadRecord(item));
    EXPECT_EQ(PWSfile::READ_FAIL, fr.ReadRecord(att));
    EXPECT_EQ(offset, fr.GetOffset());
  }
  ASSERT_TRUE(fr.Seek(effectiveEnd));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  EXPECT_EQ(-1, fr.GetOffset());
}

TEST_F(FileV4Test, HeaderTest)
{
  // header is written when file's opened for write.
  hdr.m_yubi_sk = new unsigned char[PWSfileHeader::YUBI_SK_LEN]{
    0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87, 0x78, 0x69,
    0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x0f, 0xa0, 0xb1, 0xc2, 0xd3};

  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  fw.SetHeader(hdr);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));

  PWSfileHeader hdr1 = fw.GetHeader(); // Some fields set by Open()
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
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

TEST_F(FileV4Test, HeaderDuplicateYubiSK)
{
  // Regression case: a repeated YubiKey SK header field leaked the previous
  // copy (run with ASan). The file must still open, with the last SK winning.
  const unsigned char sk1[PWSfileHeader::YUBI_SK_LEN] = {
    0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87, 0x78, 0x69,
    0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x0f, 0xa0, 0xb1, 0xc2, 0xd3};
  unsigned char sk2[PWSfileHeader::YUBI_SK_LEN];
  memcpy(sk2, sk1, sizeof(sk2));
  sk2[PWSfileHeader::YUBI_SK_LEN - 1] ^= 0xff;

  const unsigned char *cases[] = {sk1, sk2};

  for (size_t i = 0; i < NumberOf(cases); i++) {
    SCOPED_TRACE(i);
    PWSfileHeader hdr1(hdr);
    ASSERT_TRUE(hdr1.SetYubiSK(sk1, PWSfileHeader::YUBI_SK_LEN));

    PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
    fw.SetHeader(hdr1);
    // The extra SK field is passed as an "unknown" header field, which
    // WriteHeader() then emits just before the regular HDR_YUBI_SK.
    fw.SetUnknownHeaderFields(UnknownFieldList{
      UnknownFieldEntry(PWSfile::HDR_YUBI_SK, PWSfileHeader::YUBI_SK_LEN, cases[i])});
    ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
    ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

    PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
    ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
    // The regular field, holding sk1, comes last
    const PWSfileHeader hdr2 = fr.GetHeader();
    ASSERT_NE(nullptr, hdr2.m_yubi_sk);
    EXPECT_EQ(0, memcmp(sk1, hdr2.m_yubi_sk, PWSfileHeader::YUBI_SK_LEN));
    // Close() verifies the HMAC, so read to the end first
    EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
    EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  }
}

TEST_F(FileV4Test, ItemTest)
{
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(fullItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(smallItem, item);
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(fullItem, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV4Test, CustomFieldsTest)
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

  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(ci, item);
  EXPECT_EQ(raw_fields, item.GetCustomFieldsRaw());
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV4Test, MulitKeysTest)
{
  const StringX pw2(_T("Mellow Yellowerer")), pw3(_T("spr1ngtime~nAplam"));

  PWSfileV4::CKeyBlocks kbs;
  ASSERT_TRUE(kbs.AddKeyBlock(passphrase, passphrase));
  ASSERT_TRUE(kbs.AddKeyBlock(passphrase, pw2));
  ASSERT_TRUE(kbs.AddKeyBlock(passphrase, pw3));

  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);

  fw.SetKeyBlocks(kbs);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(pw2));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(fullItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(pw3));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(smallItem, item);
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(fullItem, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(smallItem, item);
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(fullItem, item);
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());

  PWSfileV4::CKeyBlocks kbs2 = fr.GetKeyBlocks();
  EXPECT_TRUE(kbs.RemoveKeyBlock(pw2));
  EXPECT_FALSE(kbs.RemoveKeyBlock(pw2));
  EXPECT_TRUE(kbs.RemoveKeyBlock(pw3));
  EXPECT_FALSE(kbs.RemoveKeyBlock(pw3));
  EXPECT_FALSE(kbs.RemoveKeyBlock(passphrase));
}

TEST_F(FileV4Test, AttTest)
{
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(attItem));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(attItem15));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(attItem16));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(attItem17));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  CItemAtt readAtt, readAtt15, readAtt16, readAtt17;
  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readAtt));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readAtt15));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readAtt16));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readAtt17));
  EXPECT_EQ(PWSfile::END_OF_FILE, fr.ReadRecord(item));
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
  attItem.SetOffset(readAtt.GetOffset());
  EXPECT_EQ(attItem, readAtt);
  attItem15.SetOffset(readAtt15.GetOffset());
  attItem16.SetOffset(readAtt16.GetOffset());
  attItem17.SetOffset(readAtt17.GetOffset());
  EXPECT_EQ(attItem15, readAtt15);
  EXPECT_EQ(attItem16, readAtt16);
  EXPECT_EQ(attItem17, readAtt17);
}

TEST_F(FileV4Test, HdrItemAttTest)
{
  PWSfileHeader hdr1;
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);

  pws_os::CUUID att_uuid = attItem.GetUUID();
  fullItem.SetAttUUID(att_uuid);

  fw.SetHeader(hdr);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));

  hdr1 = fw.GetHeader(); // Some fields set by Open()
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(fullItem));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(attItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  CItemData readData[2];
  CItemAtt readAtt;
  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readData[0]));
  EXPECT_EQ(fullItem, readData[0]);
  EXPECT_EQ(PWSfile::WRONG_RECORD, fr.ReadRecord(readData[1])); // att here!
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(readAtt));
  attItem.SetOffset(readAtt.GetOffset());
  EXPECT_EQ(attItem, readAtt);
  EXPECT_EQ(PWSfile::SUCCESS, fr.Close());
}

TEST_F(FileV4Test, CoreReadRecordFailure)
{
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  // Remove one HMAC byte so the record ends beyond the effective file length.
  FILE *fp = pws_os::FOpen(fname, _T("rb"));
  ASSERT_NE(nullptr, fp);
  const size_t fileLength = pws_os::fileLength(fp);
  ASSERT_GT(fileLength, size_t(SHA256::HASHLEN));
  std::vector<unsigned char> bytes(fileLength - 1);
  ASSERT_EQ(bytes.size(), fread(bytes.data(), 1, bytes.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));
  fp = pws_os::FOpen(fname, _T("wb"));
  ASSERT_NE(nullptr, fp);
  ASSERT_EQ(bytes.size(), fwrite(bytes.data(), 1, bytes.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));

  EXPECT_EQ(PWSfile::READ_FAIL, core.ReadFile(fname.c_str(), passphrase));
  EXPECT_EQ(1U, core.GetNumEntries());
}

TEST_F(FileV4Test, CoreReadAttachmentFailure)
{
  for (bool trailingEntry : {false, true}) {
    SCOPED_TRACE(trailingEntry);
    CItemAtt missingContent;
    missingContent.CreateUUID();
    PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
    ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
    ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(missingContent));
    if (trailingEntry) {
      ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
    }
    ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

    // A valid database HMAC must not hide a malformed attachment.
    core.ClearDBData();
    EXPECT_EQ(PWSfile::READ_FAIL, core.ReadFile(fname.c_str(), passphrase));
    EXPECT_EQ(0U, core.GetNumAtts());
    EXPECT_EQ(0U, core.GetNumEntries());
  }
}

TEST_F(FileV4Test, CoreReadFileReplacesYubiSK)
{
  // Opening a DB without a YubiKey SK after one with a SK must drop the
  // old SK (regression: PWSfileHeader::operator= leaked it - run with ASan).
  const unsigned char sk[PWSfileHeader::YUBI_SK_LEN] = {
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
    0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14};

  core.SetPassKey(passphrase);
  ASSERT_TRUE(core.SetYubiSK(sk, sizeof(sk)));
  ASSERT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), PWSfile::V40));

  core.ClearDBData();
  ASSERT_EQ(PWSfile::SUCCESS, core.ReadFile(fname.c_str(), passphrase, true));
  ASSERT_NE(nullptr, core.GetYubiSK());
  EXPECT_EQ(0, memcmp(sk, core.GetYubiSK(), sizeof(sk)));

  // Replace it with a DB that has no YubiKey SK
  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  fw.SetHeader(hdr);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.WriteRecord(smallItem));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  core.ClearDBData();
  ASSERT_EQ(PWSfile::SUCCESS, core.ReadFile(fname.c_str(), passphrase, true));
  EXPECT_EQ(nullptr, core.GetYubiSK());
  EXPECT_EQ(1U, core.GetNumEntries());
}

TEST_F(FileV4Test, CoreEmptyPassKey)
{
  // Regression case: an empty passkey used to allocate a zero-length buffer that was never
  // freed when it was replaced, cleared or the core was destroyed, since
  // freeing was conditional on m_passkey_len > 0 (run with ASan).

  // Replace empty passkey
  core.SetPassKey(_T(""));
  core.SetPassKey(passphrase);

  // Clear empty passkey
  core.SetPassKey(_T(""));
  core.ClearDBData();

  // Leave an empty passkey for the destructor
  core.SetPassKey(_T(""));
}

TEST_F(FileV4Test, CoreCheckEmptyPassKey)
{
  // Regression case: checking an empty passkey against an empty in-memory
  // passkey used to call EncryptPassword() with len 0 (asserts in debug builds)
  // and memcmp() with a null m_passkey.
  // An empty filename makes CheckPasskey() compare against the in-memory passkey.

  core.SetPassKey(_T(""));
  EXPECT_EQ(PWSfile::SUCCESS, core.CheckPasskey(_T(""), _T("")));

  core.SetPassKey(passphrase);
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.CheckPasskey(_T(""), _T("")));
}

TEST_F(FileV4Test, CoreCheckPassKeyInMemory)
{
  // Regression case: CheckPasskey() compared the passkey's length in characters
  // against the stored length in bytes, so a correct non-empty passkey was always
  // rejected. Its buffer was also rounded to 8 bytes while EncryptPassword()
  // writes whole TwoFish blocks (16 bytes) which triggered a buffer overflow in ASan.
  // An empty filename makes CheckPasskey() compare against the in-memory passkey.

  core.SetPassKey(passphrase);
  EXPECT_EQ(PWSfile::SUCCESS, core.CheckPasskey(_T(""), passphrase));

  // Same length, different content
  StringX wrong(passphrase);
  wrong[0] = wrong[0] == _T('x') ? _T('y') : _T('x');
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.CheckPasskey(_T(""), wrong));

  // Different length
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.CheckPasskey(_T(""), passphrase + _T("!")));
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.CheckPasskey(_T(""), _T("")));

  // Passkey shorter than half a TwoFish block
  const StringX shortKey(_T("a"));
  core.SetPassKey(shortKey);
  EXPECT_EQ(PWSfile::SUCCESS, core.CheckPasskey(_T(""), shortKey));

  // A passkey whose length in characters equals the stored length in bytes mustn't match
  const StringX charsEqBytes(shortKey.length() * sizeof(TCHAR), _T('a'));
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.CheckPasskey(_T(""), charsEqBytes));
}

TEST_F(FileV4Test, CoreRWTest)
{
  const StringX passkey(L"3rdMambo");

  fullItem.SetAttUUID(attItem.GetUUID());
  EXPECT_EQ(0U, attItem.GetRefcount());

  core.SetPassKey(passkey);
  core.Execute(AddEntryCommand::Create(&core, fullItem, pws_os::CUUID::NullUUID(), &attItem));
  EXPECT_TRUE(core.HasAtt(attItem.GetUUID()));
  EXPECT_EQ(1U, core.GetAtt(attItem.GetUUID()).GetRefcount());
  EXPECT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), PWSfile::V40));

  core.ClearDBData();
  EXPECT_EQ(PWSfile::WRONG_PASSWORD, core.ReadFile(fname.c_str(), L"WrongPassword", true));
  EXPECT_EQ(PWSfile::SUCCESS, core.ReadFile(fname.c_str(), passkey, true));
  ASSERT_EQ(1U, core.GetNumEntries());
  ASSERT_EQ(1U, core.GetNumAtts());
  ASSERT_TRUE(core.Find(fullItem.GetUUID()) != core.GetEntryEndIter());

  const CItemData readFullItem = core.GetEntry(core.Find(fullItem.GetUUID()));
  EXPECT_TRUE(readFullItem.HasAttRef());
  EXPECT_EQ(attItem.GetUUID(), readFullItem.GetAttUUID());
  EXPECT_EQ(fullItem, readFullItem);
  ASSERT_TRUE(core.HasAtt(attItem.GetUUID()));
  EXPECT_EQ(1U, core.GetAtt(attItem.GetUUID()).GetRefcount());

  core.Execute(DeleteEntryCommand::Create(&core, readFullItem));
  ASSERT_EQ(0U, core.GetNumEntries());
  ASSERT_EQ(0U, core.GetNumAtts());
}

TEST_F(FileV4Test, CoreFullDeviceAttachmentWrite)
{
  // Exceed stdio buffering so the write error is raised while the
  // decrypted attachment content is held in memory (run with ASan).
  if (!pws_os::FileExists(_T("/dev/full")))
    GTEST_SKIP() << "/dev/full not available";
  CItemAtt largeAtt;
  largeAtt.CreateUUID();
  largeAtt.SetTitle(L"Large attachment");
  largeAtt.SetMediaType(L"application/octet-stream");
  const std::vector<unsigned char> content(64 * 1024, 0x5a);
  largeAtt.SetContent(content.data(), content.size());
  smallItem.SetAttUUID(largeAtt.GetUUID());

  core.SetPassKey(passphrase);
  core.Execute(AddEntryCommand::Create(&core, smallItem, pws_os::CUUID::NullUUID(), &largeAtt));
  EXPECT_EQ(PWScore::FAILURE, core.WriteFile(_T("/dev/full"), PWSfile::V40, false));
}

TEST_F(FileV4Test, PasskeyTest)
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

  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fw.WriteRecord(ci));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());
  ASSERT_TRUE(pws_os::FileExists(fname));

  PWSfileV4 fr(fname.c_str(), PWSfile::Read, PWSfile::V40);
  ASSERT_EQ(PWSfile::SUCCESS, fr.Open(passphrase));
  EXPECT_EQ(PWSfile::SUCCESS, fr.ReadRecord(item));
  EXPECT_EQ(ci, item);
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

TEST_F(FileV4Test, BadFilterKeepOrDiscard)
{
#if defined(USE_XML_LIBRARY) && (defined(_WIN32) || USE_XML_LIBRARY != MSXML)
  // Without the schema the filters are always kept, without asking
  if (!pws_os::FileExists(PWSdirs::GetXMLDir() + PWSFilters::schema_filename))
    GTEST_SKIP() << "Filter schema not found";
#endif
  // Simulate a stored filter that the current version can't parse
  const char badXML[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><filters version=\"1\"><bogus/>";
  UnknownFieldList uhfl;
  uhfl.push_back(UnknownFieldEntry(PWSfileV4::HDR_FILTERS, sizeof(badXML) - 1,
                                   reinterpret_cast<const unsigned char *>(badXML)));

  PWSfileV4 fw(fname.c_str(), PWSfile::Write, PWSfile::V40);
  fw.SetUnknownHeaderFields(uhfl);
  ASSERT_EQ(PWSfile::SUCCESS, fw.Open(passphrase));
  ASSERT_EQ(PWSfile::SUCCESS, fw.Close());

  // User says keep: carried over to the next save as an unknown header field.
  // User says don't keep: dropped.
  for (bool keep : {true, false}) {
    SCOPED_TRACE(keep);
    TestAsker asker(keep);
    PWSfile::VERSION version = PWSfile::V40;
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

TEST_F(FileV4Test, V3ToV4AttachmentConversion) {
  // Create a V3 record with attachment
  CItemData v3Item;
  v3Item.CreateUUID();
  v3Item.SetTitle(L"Test att conversion");
  v3Item.SetPassword(L"mandatory field...");
  v3Item.SetAttFileName(L"test.txt");
  v3Item.SetAttMediaType(L"text/plain");

  std::vector<unsigned char> content{ 't','e','s','t' };
  v3Item.SetAttContent(content.data(), content.size());

  time_t mtime = 1234567890;
  v3Item.SetAttModificationTime(mtime);


  core.SetPassKey(passphrase);
  core.Execute(AddEntryCommand::Create(&core, v3Item));
  EXPECT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), PWSfile::V40));

  core.ClearDBData();
  EXPECT_EQ(PWSfile::SUCCESS, core.ReadFile(fname.c_str(), passphrase, true));
  ASSERT_EQ(1U, core.GetNumEntries());
  ASSERT_EQ(1U, core.GetNumAtts());
  ASSERT_TRUE(core.Find(v3Item.GetUUID()) != core.GetEntryEndIter());

  const CItemData readFullItem = core.GetEntry(core.Find(v3Item.GetUUID()));

  // Following SHOULD NOT exist in item read from V4 file
  EXPECT_FALSE(readFullItem.IsAttTitleSet());
  EXPECT_FALSE(readFullItem.IsAttMediaTypeSet());
  EXPECT_FALSE(readFullItem.IsAttFileNameSet());
  EXPECT_FALSE(readFullItem.IsAttModificationTimeSet());
  EXPECT_FALSE(readFullItem.IsAttContentSet());

  // ensure that V4 attachment exists and has correct data
  EXPECT_TRUE(readFullItem.HasAttRef());
  EXPECT_TRUE(core.HasAtt(readFullItem.GetAttUUID()));

  const CItemAtt& att = core.GetAtt(readFullItem.GetAttUUID());
  EXPECT_EQ(1U, att.GetRefcount());
  EXPECT_EQ(att.GetFileName(), L"test.txt");
  EXPECT_EQ(att.GetMediaType(), L"text/plain");
  EXPECT_EQ(att.GetContentLength(), content.size());

  std::vector<unsigned char> v4content(att.GetContentSize());
  att.GetContent(&v4content[0], v4content.size());
  v4content.resize(att.GetContentLength());
  EXPECT_EQ(v4content, content);

  time_t v4mtime;
  att.GetFileMTime(v4mtime);
  EXPECT_EQ(v4mtime, mtime);
}

TEST_F(FileV4Test, V3ToV4EmptyAttachmentConversion) {
  // A V3 record with the attachment of a zero-byte file: no content field
  CItemData v3Item;
  v3Item.CreateUUID();
  v3Item.SetTitle(L"Empty attachment");
  v3Item.SetPassword(L"mandatory field...");
  v3Item.SetAttFileName(L"empty.txt");
  v3Item.SetAttMediaType(L"text/plain");
  v3Item.SetAttModificationTime(1234567890);
  ASSERT_FALSE(v3Item.IsAttContentSet());

  CItemData otherItem;
  otherItem.CreateUUID();
  otherItem.SetTitle(L"Other entry");
  otherItem.SetPassword(L"another password");

  core.SetPassKey(passphrase);
  core.Execute(AddEntryCommand::Create(&core, v3Item));
  core.Execute(AddEntryCommand::Create(&core, otherItem));
  EXPECT_EQ(PWSfile::SUCCESS, core.WriteFile(fname.c_str(), PWSfile::V40));
  EXPECT_EQ(0U, core.GetNumAtts());

  // The discarded attachment is logged, with the entry's UUID
  const StringX sxUUID = v3Item.GetUUID();
  const stringT log = PWSLog::GetLog()->DumpLog();
  EXPECT_NE(stringT::npos, log.find(_T("discarding empty attachment")));
  EXPECT_NE(stringT::npos, log.find(sxUUID.c_str()));

  // The file must be readable, with both entries
  core.ClearDBData();
  EXPECT_EQ(PWSfile::SUCCESS, core.ReadFile(fname.c_str(), passphrase, true));
  ASSERT_EQ(2U, core.GetNumEntries());
  EXPECT_EQ(0U, core.GetNumAtts());
  ASSERT_TRUE(core.Find(otherItem.GetUUID()) != core.GetEntryEndIter());
  ASSERT_TRUE(core.Find(v3Item.GetUUID()) != core.GetEntryEndIter());

  const CItemData readItem = core.GetEntry(core.Find(v3Item.GetUUID()));
  EXPECT_EQ(L"mandatory field...", readItem.GetPassword());
  EXPECT_FALSE(readItem.HasAttRef());
  EXPECT_FALSE(readItem.IsAttTitleSet());
  EXPECT_FALSE(readItem.IsAttMediaTypeSet());
  EXPECT_FALSE(readItem.IsAttFileNameSet());
  EXPECT_FALSE(readItem.IsAttModificationTimeSet());
  EXPECT_FALSE(readItem.IsAttContentSet());
}
