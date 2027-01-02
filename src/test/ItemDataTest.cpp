/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// ItemDataTest.cpp: Unit test for CItemData class

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "core/ItemData.h"
#include "core/PWSprefs.h"
#include "core/PWHistory.h"
#include "core/PWSfile.h"
#include "gtest/gtest.h"

// A fixture for factoring common code across tests
class ItemDataTest : public testing::Test
{
protected:
  ItemDataTest(); // to init members
  CItemData emptyItem, fullItem;
  void SetUp() override;

  // members used to populate and test fullItem:
  const StringX title, password, user, notes, group;
  const StringX url, at, email, polname, symbols, runcmd;
  const time_t aTime, cTime, xTime, pmTime, rmTime;
  const int16 iDCA, iSDCA;
  const int32 xTimeInt, kbs;
  time_t tVal;
  int16 iVal16;
  int32 iVal32;
};

ItemDataTest::ItemDataTest()
  : title(_T("a-title")), password(_T("b-password!?")),
    user(_T("C-UserR-ינור")), // non-English
    notes(_T("N is for notes\nwhich can span lines\r\nin several ways.")),
    group(_T("Groups.are.nested.by.dots")), url(_T("http://pwsafe.org/")),
    at(_T("\\u\\t\\t\\n\\p\\t\\n")), email(_T("joe@spammenot.com")),
    polname(_T("liberal")), symbols(_T("<-_+=@?>")), runcmd(_T("Run 4 your life")),
    aTime(1409901292), // time test was first added, from http://www.unixtimestamp.com/
    cTime(1409901293), xTime(1409901294), pmTime(1409901295), rmTime(1409901296),
    iDCA(3), iSDCA(8), xTimeInt(42), kbs(0x12345678),
    tVal(0), iVal16(-1), iVal32(-1)
{}

void ItemDataTest::SetUp()
{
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
  fullItem.SetXTimeInt(xTimeInt);
  fullItem.SetKBShortcut(kbs);
  fullItem.SetPasskeyCredentialID(VectorX<unsigned char>(64, 1));
  fullItem.SetPasskeyRelyingPartyID(_T("example.com"));
  fullItem.SetPasskeyUserHandle(VectorX<unsigned char>(32, 2));
  fullItem.SetPasskeyAlgorithmID(-7);
  fullItem.SetPasskeyPrivateKey(VectorX<unsigned char>(512, 3));
  fullItem.SetPasskeySignCount(0);
}

// And now the tests...

TEST_F(ItemDataTest, EmptyItems)
{
  CItemData di2;
  const StringX t(L"title");
  EXPECT_TRUE(emptyItem == di2);

  emptyItem.SetTitle(t);
  EXPECT_FALSE(emptyItem == di2);  

  di2.SetTitle(t);
  EXPECT_TRUE(emptyItem == di2);
}

TEST_F(ItemDataTest, CopyCtor)
{
  emptyItem.SetTitle(_T("title"));
  emptyItem.SetPassword(_T("password!"));

  CItemData di2(emptyItem);
  EXPECT_TRUE(emptyItem == di2);
}

TEST_F(ItemDataTest, Assignment)
{
  CItemData d1;
  CItemData d2;
  d1.SetTitle(_T("title"));
  d1.SetPassword(_T("password!"));
  d2.SetTitle(_T("eltit"));
  d2.SetPassword(_T("!drowssap"));
  d2 = d1;
  EXPECT_TRUE(d1 == d2);  
}

TEST_F(ItemDataTest, Getters_n_Setters)
{
  // Setters called in SetUp()
  EXPECT_EQ(title, fullItem.GetTitle());
  EXPECT_EQ(password, fullItem.GetPassword());
  EXPECT_EQ(user, fullItem.GetUser());
  EXPECT_EQ(notes, fullItem.GetNotes());
  EXPECT_EQ(group, fullItem.GetGroup());
  EXPECT_EQ(url, fullItem.GetURL());
  EXPECT_EQ(at, fullItem.GetAutoType());
  EXPECT_EQ(email, fullItem.GetEmail());
  EXPECT_EQ(polname, fullItem.GetPolicyName());
  EXPECT_EQ(symbols, fullItem.GetSymbols());
  EXPECT_EQ(runcmd, fullItem.GetRunCommand());
  EXPECT_EQ(aTime, fullItem.GetATime(tVal));
  EXPECT_EQ(cTime, fullItem.GetCTime(tVal));
  EXPECT_EQ(xTime, fullItem.GetXTime(tVal));
  EXPECT_EQ(pmTime, fullItem.GetPMTime(tVal));
  EXPECT_EQ(rmTime, fullItem.GetRMTime(tVal));
  EXPECT_EQ(iDCA, fullItem.GetDCA(iVal16));
  EXPECT_EQ(iSDCA, fullItem.GetShiftDCA(iVal16));
  EXPECT_EQ(xTimeInt, fullItem.GetXTimeInt(iVal32));
  EXPECT_EQ(kbs, fullItem.GetKBShortcut(iVal32));
  EXPECT_EQ(StringX(_T("example.com")), fullItem.GetPasskeyRelyingPartyID());
  EXPECT_EQ(-7, fullItem.GetPasskeyAlgorithmID());
  EXPECT_EQ(0U, fullItem.GetPasskeySignCount());
  EXPECT_EQ(VectorX<unsigned char>(64, 1), fullItem.GetPasskeyCredentialID());
  EXPECT_EQ(VectorX<unsigned char>(32, 2), fullItem.GetPasskeyUserHandle());
  EXPECT_EQ(VectorX<unsigned char>(512, 3), fullItem.GetPasskeyPrivateKey());
  EXPECT_FALSE(fullItem.IsProtected()); // default value

  fullItem.SetProtected(true); // modify
  EXPECT_TRUE(fullItem.IsProtected());

  fullItem.SetProtected(false); // modify back to default
  EXPECT_FALSE(fullItem.IsProtected());
}

TEST_F(ItemDataTest, PlainTextSerialization)
{
  std::vector<char> v;
  emptyItem.SerializePlainText(v);
  CItemData di;
  EXPECT_TRUE(di.DeSerializePlainText(v));
  EXPECT_EQ(emptyItem, di);

  fullItem.SerializePlainText(v);
  EXPECT_TRUE(di.DeSerializePlainText(v));
  EXPECT_EQ(fullItem, di);
}

TEST_F(ItemDataTest, PasswordHistory)
{
  const StringX pw1(L"banana-0rchid");
  const StringX pw2(L"banana-1rchid");
  const StringX pw3(L"banana-2rchid");
  const StringX pw4(L"banana-5rchid");
  const StringX emptyHeader(L"00000");
  const StringX last1Header(L"10303");
  const StringX alteredHeader(L"00c02");

  PWSprefs *prefs = PWSprefs::GetInstance();
  prefs->SetPref(PWSprefs::SavePasswordHistory, true);
  prefs->SetPref(PWSprefs::NumPWHistoryDefault, 3);

  CItemData di;
  di.SetCTime();
  di.SetPassword(pw1); // first time must be Set, not Update!
  di.UpdatePassword(pw2);
  EXPECT_FALSE(di.GetPWHistory().empty());

  {
    PWHistList pwhl(di.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_TRUE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(3U, pwhl.getMax());
    EXPECT_EQ(1U, pwhl.size());
    EXPECT_EQ(pw1, pwhl[0].password);
    EXPECT_EQ(di.GetPWHistory(), (StringX)pwhl);
  }

  di.UpdatePassword(pw3);

  {
    PWHistList pwhl(di.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_TRUE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(3U, pwhl.getMax());
    EXPECT_EQ(2U, pwhl.size());
    EXPECT_EQ(pw1, pwhl[0].password);
    EXPECT_EQ(pw2, pwhl[1].password);
    EXPECT_EQ(di.GetPWHistory(), (StringX)pwhl);
  }

  di.UpdatePassword(pw4);

  {
    PWHistList pwhl(di.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_TRUE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(3U, pwhl.getMax());
    EXPECT_EQ(3U, pwhl.size());
    EXPECT_EQ(pw1, pwhl[0].password);
    EXPECT_EQ(pw2, pwhl[1].password);
    EXPECT_EQ(pw3, pwhl[2].password);
    EXPECT_EQ(di.GetPWHistory(), (StringX)pwhl);
  }

  di.UpdatePassword(L"Last1");

  {
    PWHistList pwhl(di.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_TRUE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(3U, pwhl.getMax());
    EXPECT_EQ(3U, pwhl.size());
    EXPECT_EQ(pw2, pwhl[0].password);
    EXPECT_EQ(pw3, pwhl[1].password);
    EXPECT_EQ(pw4, pwhl[2].password);
    EXPECT_EQ(di.GetPWHistory(), (StringX)pwhl);

    EXPECT_EQ(last1Header, pwhl.MakePWHistoryHeader());
    EXPECT_EQ(pw4, PWHistList::GetPreviousPassword(di.GetPWHistory()));

    // Reduce the max and make sure the oldest is removed
    pwhl.setMax(2);
    PWHistList pwh2(pwhl, PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_TRUE(pwh2.isSaving());
    EXPECT_EQ(0U, pwh2.getErr());
    EXPECT_EQ(2U, pwh2.getMax());
    EXPECT_EQ(2U, pwh2.size());
    EXPECT_EQ(pw3, pwh2[0].password);
    EXPECT_EQ(pw4, pwh2[1].password);

    pwhl.setMax(12);
    pwhl.setSaving(false);
    EXPECT_FALSE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(12U, pwhl.getMax());
    EXPECT_EQ(2U, pwhl.size());
    EXPECT_EQ(alteredHeader, pwhl.MakePWHistoryHeader());
    EXPECT_EQ(pw4, PWHistList::GetPreviousPassword(pwhl));
  }

  {
    // Test the copy constructor
    PWHistList pwh_first(di.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    PWHistList pwhl = pwh_first;
    EXPECT_TRUE(pwhl.isSaving());
    EXPECT_EQ(0U, pwhl.getErr());
    EXPECT_EQ(3U, pwhl.getMax());
    EXPECT_EQ(3U, pwhl.size());
    EXPECT_EQ(pw2, pwhl[0].password);
    EXPECT_EQ(pw3, pwhl[1].password);
    EXPECT_EQ(pw4, pwhl[2].password);
    EXPECT_EQ(di.GetPWHistory(), (StringX)pwhl);
  }

  {
    // Test the default constructor
    PWHistList pwh;
    EXPECT_EQ(emptyHeader, pwh.MakePWHistoryHeader());
  }

  EXPECT_EQ(emptyHeader, PWHistList::MakePWHistoryHeader(false, 0));
  EXPECT_EQ(emptyHeader, PWHistList::MakePWHistoryHeader(false, 0, 0));
}

TEST_F(ItemDataTest, PasswordHistoryReadsBothUnicodeLengths)
{
  const StringX oldestPassword(L"A\U0001f34eB");
  const std::vector<StringX> expectedPasswords = {
    oldestPassword, L"FifteenMoreChars", L"two", L"three", L"four"
  };
  const StringX laterRecords = L"600000010010FifteenMoreChars"
                               L"600000020003two"
                               L"600000030005three"
                               L"600000040004four";
  // A, U+1F34E, and B occupy three Unicode scalars and four UTF-16 code units.
  for (const wchar_t *firstHeader : {L"10505600000000003", L"10505600000000004"}) {
    SCOPED_TRACE(firstHeader);
    const StringX history = firstHeader + oldestPassword + laterRecords;
    CItemData item(fullItem);
    item.SetPWHistory(history);

    const PWHistList decoded(item.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    ASSERT_EQ(expectedPasswords.size(), decoded.size());
    EXPECT_TRUE(decoded.isSaving());
    EXPECT_EQ(5U, decoded.getMax());
    EXPECT_EQ(0U, decoded.getErr());
    for (size_t i = 0; i < expectedPasswords.size(); ++i) {
      EXPECT_EQ(expectedPasswords[i], decoded[i].password);
      EXPECT_EQ(time_t(0x60000000 + i), decoded[i].changetttdate);
    }
    EXPECT_TRUE(item.ValidatePWHistory());
    EXPECT_EQ(history, item.GetPWHistory());

    const StringX previousPassword(L"current-\U0001f34e!");
    item.SetPassword(previousPassword);
    item.SetPMTime(0x60000005);
    item.UpdatePassword(L"new-password");

    const PWHistList rotated(item.GetPWHistory(), PWSUtil::TMC_ASC_UNKNOWN);
    ASSERT_EQ(expectedPasswords.size(), rotated.size());
    EXPECT_EQ(0U, rotated.getErr());
    for (size_t i = 0; i + 1 < expectedPasswords.size(); ++i)
      EXPECT_EQ(expectedPasswords[i + 1], rotated[i].password);
    EXPECT_EQ(previousPassword, rotated.back().password);
    const StringX previousRecord =
      (sizeof(wchar_t) == 2 ? L"60000005000b" : L"60000005000a") + previousPassword;
    EXPECT_EQ(L"10505" + laterRecords + previousRecord, item.GetPWHistory());
  }
}

TEST_F(ItemDataTest, PasswordHistoryPreservesIncompleteUnicodeData)
{
  const StringX oldestPassword(L"A\U0001f34eB");
  const StringX incompleteRecords = L"600000010010FifteenMoreChars"
                                    L"600000020003two"
                                    L"600000030005three"
                                    L"600000040004fou";
  for (const wchar_t *firstHeader : {L"10505600000000003", L"10505600000000004"}) {
    SCOPED_TRACE(firstHeader);
    CItemData item(fullItem);
    const StringX history = firstHeader + oldestPassword + incompleteRecords;
    item.SetPWHistory(history);

    PWHistList decoded(history, PWSUtil::TMC_ASC_UNKNOWN);
    EXPECT_EQ(history, static_cast<StringX>(decoded));

    item.ValidatePWHistory();
    EXPECT_EQ(history, item.GetPWHistory());

    item.SetPWHistory(history);
    const StringX newPassword(L"new-password");
    item.UpdatePassword(newPassword);
    EXPECT_EQ(newPassword, item.GetPassword());
    EXPECT_EQ(history, item.GetPWHistory());
  }
}

TEST_F(ItemDataTest, PasswordHistoryPreservesAmbiguousUnicodeData)
{
  // Both counts parse two complete rows. The shifted header changes the
  // second password from 0 followed by 0x1110 characters to just those characters.
  const StringX history = L"10202600000000002\U0001f34e6666666611110" +
                         StringX(0x1110, L'z');
  PWHistList decoded(history, PWSUtil::TMC_ASC_UNKNOWN);
  EXPECT_EQ(history, static_cast<StringX>(decoded));

  fullItem.SetPWHistory(history);
  fullItem.ValidatePWHistory();
  EXPECT_EQ(history, fullItem.GetPWHistory());

  const StringX newPassword(L"new-password");
  fullItem.UpdatePassword(newPassword);
  EXPECT_EQ(newPassword, fullItem.GetPassword());
  EXPECT_EQ(history, fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryPreservesRowsWhenOutgoingPasswordIsTooLong)
{
  const StringX largestPassword(0xffff, L'x');
  const StringX oversizedPassword(0x10000, L'x');
  fullItem.SetPWHistory(L"10301" L"600000000003one");
  fullItem.SetPassword(largestPassword);
  fullItem.SetPMTime(0x60000001);
  fullItem.UpdatePassword(oversizedPassword);

  const StringX stored = fullItem.GetPWHistory();
  ASSERT_TRUE(stored == L"10302" L"600000000003one" L"60000001ffff" + largestPassword);

  fullItem.UpdatePassword(L"new-password");
  EXPECT_EQ(StringX(L"new-password"), fullItem.GetPassword());
  EXPECT_TRUE(stored == fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryRotationPreservesUnwritableRetainedRow)
{
  StringX weird_password;
  // This fits a four-digit scalar count and exceeds a four-digit UTF-16 count.
  for (size_t i = 0; i < 0x8000; ++i)
    weird_password += L"\U0001f34e";

  const StringX stored = L"10301" L"600000008000" + weird_password;
  PWHistList decoded(stored, PWSUtil::TMC_ASC_UNKNOWN);
  ASSERT_EQ(1U, decoded.size());
  EXPECT_EQ(0U, decoded.getErr());
  EXPECT_TRUE(weird_password == decoded.front().password);
  EXPECT_TRUE(stored == static_cast<StringX>(decoded));

  fullItem.SetPWHistory(stored);
  fullItem.SetPassword(L"previous");
  fullItem.SetPMTime(0x60000001);
  fullItem.UpdatePassword(L"new-password");
  EXPECT_EQ(StringX(L"new-password"), fullItem.GetPassword());
  if (sizeof(wchar_t) == 2) {
    EXPECT_TRUE(stored == fullItem.GetPWHistory());
  } else {
    EXPECT_TRUE(fullItem.GetPWHistory() ==
                L"10302" L"600000008000" + weird_password + L"600000010008previous");
  }

  // With a limit of one, the long row expires and rotation can proceed.
  fullItem.SetPWHistory(L"10101" L"600000008000" + weird_password);
  fullItem.SetPassword(L"previous");
  fullItem.SetPMTime(0x60000001);
  fullItem.UpdatePassword(L"new-password");
  EXPECT_EQ(StringX(L"10101" L"600000010008previous"), fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryRotationPreservesRowsWhenOutputIsAmbiguous)
{
  const StringX apples(L"\U0001f34e\U0001f34e\U0001f34e\U0001f34e");
  // The new native encoding would have two complete parses. The scalar
  // interpretation takes four timestamp digits as part of the oldest password.
  const bool nativeUtf16 = sizeof(wchar_t) == 2;
  const StringX stored = L"10201" L"000000000008" + apples +
                         (nativeUtf16 ? L"" : L"6016");
  fullItem.SetPWHistory(stored);
  const PWHistList history(stored, PWSUtil::TMC_ASC_UNKNOWN);
  ASSERT_EQ(1U, history.size());

  fullItem.SetPassword(nativeUtf16 ? L"0004abcd" : L"abcd");
  fullItem.SetPMTime(nativeUtf16 ? 0x60166223 : 0x62230008);
  fullItem.UpdatePassword(L"new-password");

  EXPECT_EQ(StringX(L"new-password"), fullItem.GetPassword());
  EXPECT_EQ(stored, fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryRotationRetainsUnsignedTimestamps)
{
  if (sizeof(time_t) == 4)
    GTEST_SKIP() << "This test requires time_t values above INT32_MAX";

  fullItem.SetPWHistory(L"10202" L"600000000001\U0001f34e" L"800000000003one");
  fullItem.SetPassword(L"previous");
  fullItem.SetPMTime(static_cast<time_t>(0x80000001u));
  fullItem.UpdatePassword(L"new-password");

  const StringX stored = fullItem.GetPWHistory();
  ASSERT_EQ(StringX(L"10202" L"800000000003one" L"800000010008previous"), stored);
  const PWHistList history(stored, PWSUtil::TMC_ASC_UNKNOWN);
  ASSERT_EQ(2U, history.size());
  EXPECT_EQ(0U, history.getErr());
  EXPECT_EQ(static_cast<time_t>(0x80000000u), history.front().changetttdate);
  EXPECT_EQ(static_cast<time_t>(0x80000001u), history.back().changetttdate);
  EXPECT_TRUE(fullItem.ValidatePWHistory());
  EXPECT_EQ(stored, fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryRotationPreservesRowsWhenTimestampIsTooLarge)
{
  if (sizeof(time_t) == 4)
    GTEST_SKIP() << "This test requires time_t values above UINT32_MAX";

  const StringX stored(L"10201" L"600000000003one");
  fullItem.SetPWHistory(stored);
  fullItem.SetPassword(L"previous");
  fullItem.SetPMTime(static_cast<time_t>(0x100000000ULL));
  fullItem.UpdatePassword(L"new-password");

  EXPECT_EQ(StringX(L"new-password"), fullItem.GetPassword());
  EXPECT_EQ(stored, fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryRotationPreservesRowsWhenPasswordContainsNul)
{
  const StringX stored(L"10201" L"600000000003one");
  fullItem.SetPWHistory(stored);
  fullItem.SetPassword(StringX(L"abc\0def", 7));
  fullItem.SetPMTime(0x60000001);
  fullItem.UpdatePassword(L"new-password");

  EXPECT_EQ(StringX(L"new-password"), fullItem.GetPassword());
  EXPECT_EQ(stored, fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, PasswordHistoryStillRepairsIncompleteAsciiData)
{
  fullItem.SetPWHistory(L"10303600000000003one"
                        L"600000010003two"
                        L"600000020005thre");

  EXPECT_FALSE(fullItem.ValidatePWHistory());
  EXPECT_EQ(StringX(L"10302600000000003one"
                    L"600000010003two"),
            fullItem.GetPWHistory());
}

TEST_F(ItemDataTest, UpdatePasswordExpiry)
{
  PWSprefs* prefs = PWSprefs::GetInstance();
  prefs->SetPref(PWSprefs::SavePasswordHistory, false);

  // A non-recurring (absolute) expiry date is independent of the password
  // and must survive a password change.
  {
    CItemData di;
    di.SetCTime();
    di.SetPassword(L"first");

    const time_t absXTime = time(nullptr) + 30 * 86400;
    di.SetXTime(absXTime);
    di.SetXTimeInt(0); // non-recurring

    di.UpdatePassword(L"second");

    time_t xt;
    di.GetXTime(xt);
    EXPECT_EQ(absXTime, xt); // unchanged

    int32 xint;
    di.GetXTimeInt(xint);
    EXPECT_EQ(0, xint);
  }

  // An entry that never expires must continue to never expire.
  {
    CItemData di;
    di.SetCTime();
    di.SetPassword(L"first");
    di.SetXTime(time_t(0));
    di.SetXTimeInt(0);

    di.UpdatePassword(L"second");

    time_t xt;
    di.GetXTime(xt);
    EXPECT_EQ(time_t(0), xt);

    int32 xint;
    di.GetXTimeInt(xint);
    EXPECT_EQ(0, xint);
  }

  // A recurring interval is relative to the password change, so the expiry
  // date must be rolled forward to 'now + interval' when the password changes.
  {
    CItemData di;
    di.SetCTime();
    di.SetPassword(L"first");
    const int32 days = 7;
    di.SetXTime(time_t(0));
    di.SetXTimeInt(days);

    const time_t before = time(nullptr);
    di.UpdatePassword(L"second");
    const time_t after = time(nullptr);

    time_t xt;
    di.GetXTime(xt);
    EXPECT_GE(xt, before + days * 86400);
    EXPECT_LE(xt, after + days * 86400);

    int32 xint;
    di.GetXTimeInt(xint);
    EXPECT_EQ(days, xint);
  }
}

TEST_F(ItemDataTest, CustomFields)
{
  const StringX raw = _T("010004Name020005Value0300012")
                      _T("000000")
                      _T("010004Wifi020004Test040003abc")
                      _T("000000")
                      _T("010006000000020006000000");
  const StringX normalized = _T("010004Name020005Value0300011")
                             _T("000000")
                             _T("010004Wifi020004Test040003abc")
                             _T("000000")
                             _T("010006000000020006000000");

  CustomFieldList custom_fields(raw);
  EXPECT_EQ(0U, custom_fields.getErr());
  EXPECT_EQ(normalized, static_cast<StringX>(custom_fields));
  ASSERT_EQ(3U, custom_fields.size());

  EXPECT_EQ(_T("Name"), custom_fields[0].GetName());
  EXPECT_EQ(_T("Value"), custom_fields[0].GetValue());
  EXPECT_TRUE(custom_fields[0].IsSensitive());

  bool found_unknown = false;
  StringX unknown_value;
  for (const auto &prop : custom_fields[1].GetProperties()) {
    if (prop.first == 0x04) {
      found_unknown = true;
      unknown_value = prop.second;
      break;
    }
  }
  EXPECT_TRUE(found_unknown);
  EXPECT_EQ(_T("abc"), unknown_value);

  EXPECT_EQ(_T("000000"), custom_fields[2].GetName());
  EXPECT_EQ(_T("000000"), custom_fields[2].GetValue());

  CItemData di;
  di.SetCustomFields(custom_fields);
  EXPECT_TRUE(di.IsCustomFieldsSet());
  EXPECT_EQ(normalized, di.GetCustomFieldsRaw());

  CustomFieldList parsed = di.GetCustomFields();
  EXPECT_EQ(0U, parsed.getErr());
  EXPECT_EQ(normalized, static_cast<StringX>(parsed));
}

TEST_F(ItemDataTest, CustomFieldsOps)
{
  CItemData di;

  CustomField cf1;
  cf1.SetName(_T("A"));
  cf1.SetValue(_T("1"));
  EXPECT_TRUE(di.AddCustomField(cf1));

  CustomField dup;
  dup.SetName(_T("A"));
  dup.SetValue(_T("2"));
  EXPECT_FALSE(di.AddCustomField(dup));

  CustomField cf2;
  cf2.SetName(_T("B"));
  cf2.SetValue(_T("2"));
  EXPECT_TRUE(di.AddCustomField(cf2));

  CustomField edit_b;
  edit_b.SetName(_T("B"));
  edit_b.SetValue(_T("3"));
  EXPECT_TRUE(di.EditCustomField(_T("B"), edit_b));

  CustomField rename_dup;
  rename_dup.SetName(_T("A"));
  rename_dup.SetValue(_T("9"));
  EXPECT_FALSE(di.EditCustomField(_T("B"), rename_dup));

  EXPECT_TRUE(di.SetCustomFieldProperty(_T("B"), CustomField::PROP_NAME, _T("C")));
  EXPECT_FALSE(di.SetCustomFieldProperty(_T("C"), CustomField::PROP_NAME, _T("A")));

  EXPECT_FALSE(di.SetCustomFieldProperty(_T("A"), CustomField::PROP_SENSITIVE, _T("10")));
  EXPECT_TRUE(di.SetCustomFieldProperty(_T("A"), CustomField::PROP_SENSITIVE, _T("1")));

  EXPECT_TRUE(di.DeleteCustomField(_T("C")));
  EXPECT_FALSE(di.DeleteCustomField(_T("C")));

  di.SetFieldValue(CItemData::CUSTOMTEXT, _T("010001A020001B03000210"));
  EXPECT_FALSE(di.AddCustomField(cf1));
}

TEST_F(ItemDataTest, CustomFieldListHasName)
{
  CustomFieldList list;

  CustomField a;
  a.SetName(_T("Alpha"));
  a.SetValue(_T("1"));
  list.push_back(a);

  CustomField b;
  b.SetName(_T("Beta"));
  b.SetValue(_T("2"));
  list.push_back(b);

  // Existing names should return true
  EXPECT_TRUE(list.HasName(StringX(_T("Alpha"))));
  EXPECT_TRUE(list.HasName(StringX(_T("Beta"))));

  // Non-existing name should return false
  EXPECT_FALSE(list.HasName(StringX(_T("Gamma"))));
}

TEST_F(ItemDataTest, UnknownFields)
{
  unsigned char u1v[] = {10, 11, 33, 57};
  unsigned char u2v[] = {92, 77, 76, 40, 65, 66};
  unsigned char u3v[] = {1};

  CItemData d1, d2;

  ASSERT_EQ(0U, d1.NumberUnknownFields());
  d1.SetUnknownField(CItemData::UNKNOWN_TESTING, sizeof(u1v), u1v);
  d1.SetUnknownField(CItemData::UNKNOWN_TESTING, sizeof(u2v), u2v);
  d1.SetUnknownField(CItemData::UNKNOWN_TESTING, sizeof(u3v), u3v);
  EXPECT_EQ(3U, d1.NumberUnknownFields());

  EXPECT_NE(d1, d2);
  d2 = d1;
  EXPECT_EQ(d1, d2);
  CItemData d3(d1);
  EXPECT_EQ(d1, d3);

  // Getting Unknown Fields is done by private
  // member functions, which make sense considering
  // how they're processed. Worth exposing an API
  // just for testing, TBD.
}

namespace {
// A minimal PWSfile stand-in that serves canned fields (followed by an
// END marker) straight from memory, with no encryption or file I/O
// involved. CItem::Read() only ever calls PWSfile::ReadField(), which
// dispatches to the virtual ReadCBC() below - everything else about
// PWSfile is irrelevant to it, so this is enough to drive
// CItemData::Read() directly.
class FakeFieldSource : public PWSfile
{
public:
  struct Field {
    unsigned char type;
    std::vector<unsigned char> data;
  };

  explicit FakeFieldSource(std::vector<Field> fields)
    : PWSfile(_T(""), PWSfile::Read, PWSfile::V30),
      m_fields(std::move(fields)), m_next(0)
  {
    // PWSfile::GetOffset() is not virtual and unconditionally calls
    // ftell(m_fd) at the end of CItem::Read() - it needs a real, open
    // FILE*, even though none of our canned field data ever goes through
    // it. std::tmpfile() is anonymous and deleted in std::exit().
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996) // tmpfile() flagged as "unsafe"; tmpfile_s() isn't portable
#endif
    m_fd = std::tmpfile();
#ifdef _MSC_VER
#pragma warning(pop)
#endif
  }

  int Open(const StringX &) override { return SUCCESS; }
  int WriteRecord(const CItemData &) override { return FAILURE; }
  int ReadRecord(CItemData &) override { return FAILURE; }

protected:
  size_t WriteCBC(unsigned char, const StringX &) override { return 0; }

  size_t ReadCBC(unsigned char &type, unsigned char *&data, size_t &length) override
  {
    if (m_next >= m_fields.size()) {
      type = CItemData::END;
      data = nullptr;
      length = 0;
      return 1;
    }
    const Field &f = m_fields[m_next++];
    type = f.type;
    length = f.data.size();
    if (length > 0) {
      data = new unsigned char[length];
      for (size_t i = 0; i < length; i++)
        data[i] = f.data[i];
    } else {
      data = nullptr;
    }
    return 1;
  }

private:
  std::vector<Field> m_fields;
  size_t m_next;
};
} // namespace

// A 1-byte KBSHORTCUT field must be rejected, not read past.
TEST_F(ItemDataTest, KBSHORTCUT_ShortLengthMustNotBeAccepted)
{
  // A UUID field is included solely so Read() doesn't trip its own,
  // unrelated ASSERT(0) for entries with no recognized UUID field type.
  FakeFieldSource src({
    {CItemData::UUID, std::vector<unsigned char>(16, 0)},
    {CItemData::KBSHORTCUT, {0x7f}},
  });

  CItemData item;
  item.Read(&src);

  // A 1-byte field must never be accepted as a 4-byte KB shortcut.
  EXPECT_FALSE(item.IsKBShortcutSet());
}
