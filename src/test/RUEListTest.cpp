/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// RUEListTest.cpp: Unit test for the list of recently used entries

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "core/PWScore.h"
#include "core/RUEList.h"
#include "gtest/gtest.h"

// The first entry is the most recently used one, both in memory and in the file
TEST(CRUEListTest, OrderSurvivesRoundTrip)
{
  PWScore core;
  CRUEList list(core);
  list.SetMax(3);

  const pws_os::CUUID a, b, c;
  list.AddRUEntry(a);
  list.AddRUEntry(b);
  list.AddRUEntry(c);

  UUIDList saved, reloaded;
  list.GetRUEList(saved);
  EXPECT_EQ(saved, (UUIDList{c, b, a}));

  CRUEList other(core);
  other.SetMax(3);
  other.SetRUEList(saved);
  other.GetRUEList(reloaded);
  EXPECT_EQ(reloaded, saved);

  // The oldest entries have to go if there's less room
  other.SetMax(2);
  other.SetRUEList(saved);
  other.GetRUEList(reloaded);
  EXPECT_EQ(reloaded, (UUIDList{c, b}));
}

// Adding an entry to a full list removes the oldest one
TEST(CRUEListTest, AddRemovesOldestWhenFull)
{
  PWScore core;
  CRUEList list(core);
  list.SetMax(3);

  const pws_os::CUUID a, b, c, d;
  list.AddRUEntry(a);
  list.AddRUEntry(b);
  list.AddRUEntry(c);
  list.AddRUEntry(d);

  UUIDList entries;
  list.GetRUEList(entries);
  EXPECT_EQ(entries, (UUIDList{d, c, b}));
}
