# TODO

Deferred cleanups and follow-ups noted while working on other things.

## Core

- **Duplicated header-reading code in `PWSfileV3` / `PWSfileV4`.**
  `ReadHeader()` in `src/core/PWSfileV3.cpp` and `src/core/PWSfileV4.cpp` are largely
  copy-pasted (e.g. the whole `HDR_FILTERS` case, including the missing-XSD and
  parse-failure handling). Factor the shared parts into `PWSfile` or a helper so fixes
  only need to be made once. They have already drifted: V3 traces the filter parse
  errors, V4 doesn't.

- **Filter parse failure with no `Asker`.**
  When a stored filter can't be parsed and there's no `m_pAsker` (e.g. CLI), the block
  is silently kept and the user is told nothing. Consider falling back to `m_pReporter`.

- **Filter-exists handling in the filter XML importers looks off.**
  In `MFilterSAX2Handlers.cpp` (and likewise the Xerces/Pugi handlers), when a filter
  with the same name exists, the existing one is erased if the user answers *No* (or
  there's no asker), and `rc` is always `IDYES`. Check whether the intended semantics
  are actually implemented.

## Tests

- **`TestAsker` is duplicated** in `src/test/FileV3Test.cpp` and `src/test/FileV4Test.cpp`.
  Move it to a shared test header if more tests need it.

- **`BadFilterKeepOrDiscard` skip guard doesn't match core on non-Windows.**
  The tests don't include `core/XML/XMLDefs.h`, so `MSXML`/`XERCES` evaluate to 0 in
  the `#if`, and on Linux the test never skips. Under ctest this is harmless
  (`PWS_XMLDIR` points at the copied XSD), but running `coretest` by hand without
  `PWS_XMLDIR` makes the test fail instead of skip. Fix by including `XMLDefs.h`.

## Translations

- **`IDSC_CANTPROCESSDBFILTERS` text changed** (now a Yes/No question about keeping
  unreadable stored filters). Update the `.po` files; until then translated builds
  show the English text.
