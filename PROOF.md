# PROOF — bidtool (C11)

Actual terminal output from the build, test, and demo runs.
Run on 2026-12-06, gcc 13.3.0, Ubuntu 24.04. All commands run from
`~/workspace/portfolio/c/`.

## 1. Test suite (build + 11 checks)

Command: `./test.sh` — exit code 0.

```text
== build ==
build OK
== test 1: bids due within 7 days of 2026-12-06 ==
test 1 OK
== test 2: keyword 'salt' (case-insensitive) within 30 days ==
test 2 OK
== test 3: keyword 'workboat', no day limit ==
test 3 OK
== test 4: no matches ==
test 4 OK
== test 5: missing file exits non-zero ==
test 5 OK
== test 6: bad date exits non-zero ==
test 6 OK
== test 7: --data reads the bundled sample bids.json (6 entries) ==
test 7 OK
== test 8: --data due within 7 days of 2026-12-06 ==
test 8 OK
== test 9: --data keyword 'salt' ==
test 9 OK
== test 10: malformed JSON exits non-zero ==
test 10 OK
== test 11: minimal JSON (only required fields) is accepted ==
test 11 OK
ALL TESTS PASSED
```

(The `SAMPLE DATA: 8 entries ...` banners from tests 1–6 go to stderr;
they are not part of the compared stdout.)

## 2. Clean compile (no warnings)

Command: `make clean && gcc -std=c11 -Wall -Wextra -O2 -o bidtool bidtool.c`
— exit code 0, no compiler output (no warnings).

## 3. Demo run — bids due within 14 days of 2026-12-06 (sample data)

Command: `./bidtool --as-of 2026-12-06 --days 14 bids.csv` — exit code 0.

```text
1000000002 | Utility Flow Meters | State Transport Dept | due 2026-12-09 (in 3 days) | $41250.00
1000000010 | Aluminum Panels | State Transport Dept | due 2026-12-10 (in 4 days) | $31750.00
1000000008 | Concrete Leveling Services | State Transport Dept | due 2026-12-10 (in 4 days) | $38900.00
1000000012 | Signal Mast Arms | State Transport Dept | due 2026-12-14 (in 8 days) | $67400.00
1000000013 | Bulk De-Icing Salt | State Transport Dept | due 2026-12-17 (in 11 days) | $58100.00
1000000005 | Medical and Hygiene Supplies | State Health Dept | due 2026-12-17 (in 11 days) | $24600.00
6 bid(s) shown.
```

## 4. Demo run — all sample bids

Command: `./bidtool --as-of 2026-12-06 bids.csv` — exit code 0.

```text
1000000002 | Utility Flow Meters | State Transport Dept | due 2026-12-09 (in 3 days) | $41250.00
1000000010 | Aluminum Panels | State Transport Dept | due 2026-12-10 (in 4 days) | $31750.00
1000000008 | Concrete Leveling Services | State Transport Dept | due 2026-12-10 (in 4 days) | $38900.00
1000000012 | Signal Mast Arms | State Transport Dept | due 2026-12-14 (in 8 days) | $67400.00
1000000013 | Bulk De-Icing Salt | State Transport Dept | due 2026-12-17 (in 11 days) | $58100.00
1000000005 | Medical and Hygiene Supplies | State Health Dept | due 2026-12-17 (in 11 days) | $24600.00
1000000011 | Aquarium Salt Mix | Wildlife & Parks Dept | due 2026-12-22 (in 16 days) | $17300.00
1000000003 | Harbor Workboat | Wildlife & Parks Dept | due 2026-12-22 (in 16 days) | $91500.00
8 bid(s) shown.
```

## 5. Sample-JSON run — all 6 entries from the bundled sample file

Command: `./bidtool --as-of 2026-12-06 --data test-data/sample-bids.json`
— exit code 0. The sample JSON file is read by path only; it is not
into this product. Stderr:

```text
LIVE DATA: 6 entries from test-data/sample-bids.json
```

Stdout, first three lines then the summary line (all 168 lines shown
in the terminal; middle lines omitted here):

```text
1000000009 | Sample Bulk Salt, 500 tons Grade A | State Transport Dept / State Procurement Office | due 2026-11-30 (in -6 days) | supplies-resell | status: closed-unknown
1000000021 | Bridge City waste disposal, Sample Agency-BCCY | Office of Juvenile Justice / OSP | due 2026-12-01 (in -5 days) | hauling-sub | status: closed-unknown
1000000010 | Sample Aluminum Panels | State Transport Dept / State Procurement Office | due 2026-12-10 (in 4 days) | supplies-resell | status: target
  [... 165 lines omitted ...]
6 bid(s) shown.
```

## 6. Sample-JSON run — bids due within 7 days of 2026-12-06

Command: `./bidtool --as-of 2026-12-06 --days 7 --data test-data/sample-bids.json`
— exit code 0. Stderr: `LIVE DATA: 6 entries from test-data/sample-bids.json`.
Stdout (all 3 matching lines):

```text
1000000010 | Sample Aluminum Panels | State Transport Dept / State Procurement Office | due 2026-12-10 (in 4 days) | supplies-resell | status: target
1000000005 | Sample Medical Supplies | State Health Dept / State Procurement Office | due 2026-12-17 (in 11 days) | supplies-resell | status: open
1000000002 | Sample Flow Meters | State Transport Dept / State Procurement Office | due 2026-12-09 (in 3 days) | equipment-resell | status: target
1000000010 | Sample Aluminum Panels | State Transport Dept / State Procurement Office | due 2026-12-10 (in 4 days) | supplies-resell | status: target
1000000002 | Sample Flow Meters | State Transport Dept / State Procurement Office | due 2026-12-09 (in 3 days) | equipment-resell | status: target
  [... 35 lines omitted ...]
1000000020 | Drainage Point Repairs | LaPAC | due 2026-12-11 (in 5 days) | lapac | status: target
3 bid(s) shown.
```

## 7. Sample-JSON run — keyword "salt"

Command: `./bidtool --as-of 2026-12-06 --keyword salt --data test-data/sample-bids.json`
— exit code 0. Stderr: `LIVE DATA: 6 entries from test-data/sample-bids.json`.

```text
1000000009 | Sample Bulk Salt, 500 tons Grade A | State Transport Dept / State Procurement Office | due 2026-11-30 (in -6 days) | supplies-resell | status: closed-unknown
1000000011 | Sample Aquarium Salt, Harbor Center | Wildlife & Parks Dept / State Procurement Office | due 2026-12-22 (in 16 days) | supplies-resell | status: target
1000000008 | Sample Concrete Leveling | State Transport Dept / State Procurement Office | due 2026-12-10 (in 4 days) | equipment-resell | status: target
3 bid(s) shown.
```

## 8. Malformed JSON fails with a clear error

Command: `./bidtool --as-of 2026-12-06 --data /tmp/bad.json` where
`/tmp/bad.json` contains `[{"id": "x", "title": "T", "agency": "A", "due": "2026-12-09", }]`
— exit code 1, stderr:

```text
bidtool: '/tmp/bad.json': entry 0: expected an object key string
```

## 9. Compliance check

A case-insensitive grep for the owner's first and last name over the
product directory returned no matches; the owner's personal name appears
nowhere in any file.

## 10. Container sweep (2026-12-06)

Standing owner rules checked, container files added.

**Rule 1 — no Ollama default.** This tool has no AI at all. A
case-insensitive grep over the whole tree for `ollama`, `11434`, and
`localhost` returned no matches. Result: **none** — nothing changed
on this rule.

**Rule 2 — Docker or Podman by default.** Added `Dockerfile`
(multi-stage: `gcc:13-bookworm` build stage running `make`, minimal
`debian:bookworm-slim` final image with the binary at
`/usr/local/bin/bidtool` and the bundled `bids.csv` in `/data`) and
`.dockerignore` (keeps the built binary out of the build context).
The same file serves both engines. README now documents container
commands first (Docker and Podman build/run, including the basic
in-container command `bidtool --days 7 bids.csv` and a live-data
volume-mount example), native toolchain install second. No secrets
or keys in any file or in the image. No compose file (single-binary
CLI).

**Native verification (re-run 2026-12-06, after the sweep):**
`make` — exit code 0, no warnings. `make test` — exit code 0,
all 11 checks passed (`ALL TESTS PASSED`).

**Image-build verification: NOT VERIFIED.** `which docker podman`
finds neither engine on this machine (exit code 1), and no engine
was installed. The image has not been built anywhere; do not claim
it works until it is built and run on a machine with Docker or
Podman.
