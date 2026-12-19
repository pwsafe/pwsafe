#!/usr/bin/env python3
"""Order- and layout-independent comparison of gettext .po/.pot files.

  po_compare.py OLD NEW              report added / removed / changed entries
  po_compare.py --ids-only POT PO    compare only the sets of msgids
  po_compare.py --canon FILE         print FILE in canonical form (sorted by
                                     msgid, one line per string, no '#:'
                                     references, no obsolete entries)

Entries are keyed by (msgctxt, msgid), so entry order, line wrapping,
source references and the header are all ignored. Works on both xgettext/
msgmerge/Poedit output and on the single-line files ResText writes.

--canon is suitable as a git textconv filter:
  git config diff.po.textconv "python3 Misc/po_compare.py --canon"
  and in .gitattributes:   *.po diff=po
                           *.pot diff=po

Exit status: 0 = equivalent, 1 = differences found, 2 = usage/IO error.
"""

import argparse
import re
import sys

KEYWORD = re.compile(r'^(msgctxt|msgid_plural|msgid|msgstr(?:\[\d+\])?)\s+"(.*)"\s*$')


class Entry:
    __slots__ = ("fields", "flags", "obsolete")

    def __init__(self):
        self.fields = {}     # keyword -> string, still escaped as in the file
        self.flags = set()   # from '#,' lines: fuzzy, c-format, ...
        self.obsolete = False

    @property
    def key(self):
        return (self.fields.get("msgctxt", ""), self.fields.get("msgid", ""))

    @property
    def translation(self):
        return tuple(sorted((k, v) for k, v in self.fields.items()
                            if k.startswith("msgstr")))

    def canon(self):
        out = []
        if self.flags:
            out.append("#, " + ", ".join(sorted(self.flags)))
        for kw in ("msgctxt", "msgid", "msgid_plural"):
            if kw in self.fields:
                out.append('%s "%s"' % (kw, self.fields[kw]))
        for kw, val in self.translation:
            out.append('%s "%s"' % (kw, val))
        return "\n".join(out)


def parse(path):
    """Return {key: Entry} for all live, non-header entries in path."""
    entries = {}
    cur, last_kw = Entry(), None

    def flush():
        nonlocal cur, last_kw
        if "msgid" in cur.fields and cur.fields["msgid"] != "" and not cur.obsolete:
            entries[cur.key] = cur
        cur, last_kw = Entry(), None

    with open(path, encoding="utf-8-sig", newline=None) as f:
        for raw in f:
            line = raw.strip()
            if line.startswith("#~"):
                cur.obsolete = True
                continue
            if not line:
                flush()
                continue
            if line.startswith("#"):
                # A comment after msgstr starts a new entry even with no blank line
                if last_kw and last_kw.startswith("msgstr"):
                    flush()
                if line.startswith("#,"):
                    cur.flags.update(x.strip() for x in line[2:].split(",") if x.strip())
                continue
            m = KEYWORD.match(line)
            if m:
                kw, val = m.groups()
                if kw in ("msgid", "msgctxt") and last_kw and last_kw.startswith("msgstr"):
                    flush()
                cur.fields[kw] = val
                last_kw = kw
            elif line.startswith('"') and line.endswith('"') and last_kw:
                cur.fields[last_kw] += line[1:-1]   # continuation line
    flush()
    return entries


def show(key):
    ctxt, msgid = key
    return ('[%s] ' % ctxt if ctxt else "") + '"%s"' % msgid


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canon", action="store_true",
                    help="print one file in canonical form and exit")
    ap.add_argument("--ids-only", action="store_true",
                    help="compare msgid sets only (e.g. .pot against .po)")
    ap.add_argument("files", nargs="+")
    args = ap.parse_args()

    # Keep output identical on Windows consoles and when redirected
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")

    try:
        if args.canon:
            if len(args.files) != 1:
                ap.error("--canon takes exactly one file")
            ents = parse(args.files[0])
            for key in sorted(ents):
                print(ents[key].canon() + "\n")
            return 0

        if len(args.files) != 2:
            ap.error("need exactly two files to compare")
        old, new = (parse(p) for p in args.files)
    except OSError as e:
        print("po_compare: %s" % e, file=sys.stderr)
        return 2

    removed = sorted(set(old) - set(new))
    added = sorted(set(new) - set(old))
    common = sorted(set(old) & set(new))
    changed, reflagged = [], []
    if not args.ids_only:
        for k in common:
            if old[k].translation != new[k].translation:
                changed.append(k)
            elif old[k].flags != new[k].flags:
                reflagged.append(k)

    print("%s: %d entries\n%s: %d entries" %
          (args.files[0], len(old), args.files[1], len(new)))
    print("removed %d, added %d, translation changed %d, flags changed %d\n" %
          (len(removed), len(added), len(changed), len(reflagged)))

    for title, keys in (("REMOVED", removed), ("ADDED", added)):
        if keys:
            print("== %s (%d)" % (title, len(keys)))
            for k in keys:
                print("  " + show(k))
            print()
    if changed:
        print("== TRANSLATION CHANGED (%d)" % len(changed))
        for k in changed:
            print("  " + show(k))
            o, n = dict(old[k].translation), dict(new[k].translation)
            for kw in sorted(set(o) | set(n)):
                if o.get(kw) != n.get(kw):
                    print('    - %s "%s"' % (kw, o.get(kw, "")))
                    print('    + %s "%s"' % (kw, n.get(kw, "")))
        print()
    if reflagged:
        print("== FLAGS CHANGED (%d)" % len(reflagged))
        for k in reflagged:
            print("  %s: {%s} -> {%s}" % (show(k), ", ".join(sorted(old[k].flags)),
                                          ", ".join(sorted(new[k].flags))))
        print()

    return 1 if (removed or added or changed or reflagged) else 0


if __name__ == "__main__":
    sys.exit(main())
