/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// FilterKeyTest.cpp: Unit tests for st_Filterkey (core/PWSFilters.h)
//
// clang static analyzer, core.uninitialized.Assign:
//   "Value assigned to field 'fpool' in implicit constructor is uninitialized"
// reported at PWSFilters.h (struct st_Filterkey), reached from
// PasswordSafeFrame::DoEditFilter(), which copies a default-constructed
// st_Filterkey into PWSFilters::Pair when the Edit Filter dialog is
// cancelled.
//
// A default-constructed st_Filterkey left 'fpool' indeterminate, so any
// copy of it (map insert, std::pair) and any later read carried garbage.
// These tests build the key on top of memory filled with a known garbage
// pattern, then check that 'fpool' has a defined value instead of the
// pattern. Before the fix they fail with fpool == 0xa5a5a5a5 (-1515870811).

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "core/PWSFilters.h"
#include "gtest/gtest.h"

#include <cstring>
#include <new>

namespace {
// Default-initialise an st_Filterkey in storage pre-filled with 0xA5 bytes,
// so an uninitialised member shows up as a recognisable value.
class GarbageFilterKey {
public:
  GarbageFilterKey()
  {
    std::memset(m_storage, 0xA5, sizeof(m_storage));
    m_key = new (m_storage) st_Filterkey;  // default-init, as in DoEditFilter()
  }
  ~GarbageFilterKey() { m_key->~st_Filterkey(); }
  GarbageFilterKey(const GarbageFilterKey &) = delete;
  GarbageFilterKey &operator=(const GarbageFilterKey &) = delete;

  st_Filterkey &key() { return *m_key; }

private:
  alignas(st_Filterkey) unsigned char m_storage[sizeof(st_Filterkey)];
  st_Filterkey *m_key;
};
} // namespace

TEST(FilterKeyTest, DefaultConstructedKeyHasDefinedPool)
{
  GarbageFilterKey g;
  EXPECT_EQ(FPOOL_LAST, g.key().fpool);
  EXPECT_TRUE(g.key().cs_filtername.empty());
}

// Mirrors the analyzer's path: the implicit copy constructor of st_Filterkey,
// invoked when building a PWSFilters::Pair and inserting it into the map.
TEST(FilterKeyTest, CopiedDefaultKeyHasDefinedPool)
{
  GarbageFilterKey g;
  st_filters filters;

  PWSFilters::Pair p(g.key(), filters);
  EXPECT_EQ(FPOOL_LAST, p.first.fpool);

  PWSFilters mapAll;
  mapAll.insert(p);
  ASSERT_EQ(1u, mapAll.size());
  EXPECT_EQ(FPOOL_LAST, mapAll.begin()->first.fpool);
}

// Keys built with an explicit pool (aggregate initialisation, as used in
// FileV3Test and the UI code) must be unaffected by the default.
TEST(FilterKeyTest, ExplicitPoolIsKept)
{
  st_Filterkey fk{FPOOL_DATABASE, _T("name")};
  EXPECT_EQ(FPOOL_DATABASE, fk.fpool);
  EXPECT_EQ(stringT(_T("name")), fk.cs_filtername);

  st_Filterkey fk2;
  fk2.fpool = FPOOL_SESSION;
  fk2.cs_filtername = _T("session");
  st_Filterkey copy(fk2);
  EXPECT_EQ(FPOOL_SESSION, copy.fpool);
  EXPECT_TRUE(copy == fk2);
}
