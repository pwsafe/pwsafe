/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

#ifndef __HASHITERS_H
#define __HASHITERS_H

// HashIters.h
// Key stretching iteration limits, and the mapping between hash iterations
// and the "Unlock Difficulty" slider shown by the UI.
//-----------------------------------------------------------------------------

#include "../os/typedefs.h"

#include <array>

// HASH_ITERATIONS is used by the key stretching algorithm.
// MIN_HASH_ITERATIONS is a lower limit - anything lower than this
// is considered inherently insecure.
// A database with a lower value is raised to MIN_HASH_ITERATIONS the next time it's saved.
// Raising the minimum does not, by itself, cause a database to be saved.
#define MIN_HASH_ITERATIONS 0x80000  // 524,288
// MAX_USABLE_HASH_ITERS is a guesstimate on what's acceptable to a user
// with a reasonably powerful CPU. Real limit's 2^32-1.
#define MAX_USABLE_HASH_ITERS (1 << 25)

static_assert(MIN_HASH_ITERATIONS < MAX_USABLE_HASH_ITERS,
              "MIN_HASH_ITERATIONS must be below MAX_USABLE_HASH_ITERS");

/**
 * Hash iterations is the value we use in the database. Unlock Difficulty is what the user sees (as a slider).
 * Here we map between them for all UI platforms.
 * Iterations are between MIN_HASH_ITERATIONS and MAX_USABLE_HASH_ITERS. Both limits are raised
 * periodically to keep up with Moore's law.
 * Unlock Difficulty is between 0 and MAX_UNLOCK_DIFFICULTY.
 * The mapping is logarithmic: each level multiplies the number of iterations by the same factor,
 * (MAX_USABLE_HASH_ITERS / MIN_HASH_ITERATIONS)^(1 / MAX_UNLOCK_DIFFICULTY).
 */

constexpr int MAX_UNLOCK_DIFFICULTY = 31;

// Builds the iteration count for each level. Evaluated only at compile time,
// so there's no floating point arithmetic at runtime.
constexpr std::array<uint32, MAX_UNLOCK_DIFFICULTY + 1> MakeUnlockDifficultyTable()
{
  // Find the factor by bisection, as std::pow() isn't constexpr
  const double range = static_cast<double>(MAX_USABLE_HASH_ITERS) / MIN_HASH_ITERATIONS;
  double lo = 1.0, hi = range;
  for (int i = 0; i < 64; i++) {
    const double mid = (lo + hi) / 2;
    double power = 1.0;
    for (int level = 0; level < MAX_UNLOCK_DIFFICULTY; level++)
      power *= mid;
    if (power < range)
      lo = mid;
    else
      hi = mid;
  }

  std::array<uint32, MAX_UNLOCK_DIFFICULTY + 1> table{};
  double iters = MIN_HASH_ITERATIONS;
  for (int level = 0; level < MAX_UNLOCK_DIFFICULTY; level++) {
    table[level] = static_cast<uint32>(iters);
    iters *= lo;
  }
  table[MAX_UNLOCK_DIFFICULTY] = MAX_USABLE_HASH_ITERS; // exact, regardless of rounding
  return table;
}

inline constexpr auto UNLOCK_DIFFICULTY_TABLE = MakeUnlockDifficultyTable();

// Returns the lowest level whose iteration count is >= iters,
// so that a value between levels is never shown as weaker than it is.
constexpr int HashItersToUnlockDifficulty(uint32 iters)
{
  int level = 0;
  while (level < MAX_UNLOCK_DIFFICULTY && UNLOCK_DIFFICULTY_TABLE[level] < iters)
    level++;
  return level;
}

constexpr uint32 UnlockDifficultyToHashIters(int level)
{
  if (level <= 0)
    return MIN_HASH_ITERATIONS;
  if (level >= MAX_UNLOCK_DIFFICULTY)
    return MAX_USABLE_HASH_ITERS;
  return UNLOCK_DIFFICULTY_TABLE[level];
}

// As above, but if level is what currentIters maps to (i.e., the user didn't change it),
// returns currentIters unchanged, so that it's never modified unintentionally (SF1640).
constexpr uint32 UnlockDifficultyToHashIters(int level, uint32 currentIters)
{
  return (level == HashItersToUnlockDifficulty(currentIters)) ?
    currentIters : UnlockDifficultyToHashIters(level);
}

#endif /* __HASHITERS_H */
