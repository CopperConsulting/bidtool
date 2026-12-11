# bidtool — bid deadline tracker (C11)

A command-line tool by **Copper Consulting Agency** (Baton Rouge, LA)
for the real day-to-day bidding workflow: read a bids file and print
the ones due within N days and/or matching a keyword.
Business tool first, portfolio piece second.

Status: built and tested locally on 2026-12-06, and proven against
bundled sample data (8 sample CSV rows plus 6 sample JSON entries).
**Not deployed** — there is no hosted version, no live data feed, and
no claim of past use. The tool never submits a bid anywhere.

Sample data — Dec 10, 2026: the bundled `bids.csv` and
`test-data/sample-bids.json` are fictional sample data for offline
demo and testing only. No real bids, suppliers, prices, or dates.

## What it does

- `--data FILE` — **LIVE DATA**: read a bids file in the ops JSON
  shape (a flat array of objects with `id`, `title`, `agency`, `due`
  (RFC3339), `kind`, `status`, plus optional `notes`, `file`,
  `priority`). The mode and entry count are printed on stderr, e.g.
  `LIVE DATA: 6 entries from test-data/sample-bids.json`. The JSON reader is
  hand-rolled, standard library only, no new dependencies; it
  tolerates missing optional fields and fails with a clear error on
  malformed input or a missing required field.
- Without `--data`, the bundled `bids.csv` is used instead and stderr
  says `SAMPLE DATA: ... (bundled sample CSV — not live bids)`. The
  sample CSV is fictional data for offline demo and testing only.
- `--days N` — show only bids due within N days of the reference date
  (`0` = due today; overdue bids are never shown with this filter).
- `--keyword STR` — show only bids whose title, agency, or category
  (CSV category / JSON kind) contains STR (case-insensitive).
- `--as-of YYYY-MM-DD` — reference date for the day count (default: today).
  This is what makes the tests deterministic.
- Prints one line per matching bid plus a `N bid(s) shown.` summary.
  Live entries show kind and ops status instead of an amount (the
  ops file carries no amount):
  `1000000009 | Sample Bulk Salt, 500 tons Grade A | State Transport Dept / State Procurement Office | due 2026-11-30 (in -6 days) | supplies-resell | status: closed-unknown`
- Exits non-zero with an error message on a missing file, a malformed
  row or JSON entry (wrong field count, bad date, bad amount, missing
  required field), or a bad option.

## Portal coverage

The tool does not log in to any portal and never fetches anything over
the network — it reads bids from a file.

- **LaPAC** — public, no login. LaPAC listings can be imported into
  a bids file in the ops JSON shape, so `--data` on that file is
  live-capable for LaPAC.
- **BidNet Direct, BidExpress, Source Louisiana / SupplierOne** —
  login-gated. The tool reads their bids only as rows imported into
  a bids file in the ops JSON shape; it does not log in or fetch them
  directly.

## Run with Docker or Podman (default)

One `Dockerfile` serves both engines — no engine-specific bits, no
secrets or keys in the image, no network access at build or run time.
The image contains the compiled binary plus the bundled sample
`bids.csv` (in `/data`).

```sh
# Docker
docker build -t bidtool .
docker run --rm bidtool --days 7 bids.csv

# Podman (same commands, same image)
podman build -t bidtool .
podman run --rm bidtool --days 7 bids.csv

# LIVE data: mount a bids file into the container
docker run --rm -v $(pwd)/test-data/sample-bids.json:/data/bids.json bidtool --data /data/bids.json --days 7
podman run --rm -v $(pwd)/test-data/sample-bids.json:/data/bids.json bidtool --data /data/bids.json --days 7
```

> Image-build note: the image was **not** build-verified on this
> machine — no Docker or Podman engine is installed here
> (`which docker podman` finds neither). Build it on a machine with
> an engine before claiming it works; the Dockerfile is standard
> multi-stage gcc → slim, and the native build it runs (`make`)
> passes with no warnings.

## Build (native, alternative)

```sh
gcc -std=c11 -Wall -Wextra -O2 -o bidtool bidtool.c
# or: make
```

No external dependencies — C11 standard library only. Tested with
gcc 13.3.0 on Ubuntu 24.04. Compiles with no warnings under
`-Wall -Wextra`.

## Run (native)

```sh
# LIVE: all bids in the sample JSON file (reference date = today)
./bidtool --data test-data/sample-bids.json

# LIVE: bids due within the next 7 days, as of 2026-12-06 (3 of 6)
./bidtool --as-of 2026-12-06 --days 7 --data test-data/sample-bids.json

# LIVE: bids mentioning "salt" (2 of 6)
./bidtool --as-of 2026-12-06 --keyword salt --data test-data/sample-bids.json

# SAMPLE: all bids in the bundled sample file (reference date = today)
./bidtool bids.csv

# SAMPLE: bids due within the next 7 days
./bidtool --days 7 bids.csv

# Any bids CSV of the same format
./bidtool --days 14 /path/to/other-bids.csv
```

A bids file is read by path only — it is not copied into this
product.

## Test

```sh
./test.sh
# or: make test
```

The script rebuilds the binary and runs eleven checks with a fixed
reference date (`--as-of 2026-12-06`): exact output for a 7-day
window, keyword filtering, a no-limit keyword search, an empty result,
a missing file (must exit non-zero), and a bad date (must exit
non-zero) against the bundled sample CSV — plus five checks against
the bundled sample JSON via `--data`: 6 sample entries with the LIVE
DATA banner, 3 bids due within 7 days, exact output for keyword
`salt` (2 bids), malformed JSON and a missing required field (both
must exit non-zero), and a minimal JSON entry with only the required
fields (must be accepted). It exits non-zero on the first mismatch.

## Repository

Home for this product is its own repo in the Copper Consulting
organization, `github.com/CopperConsulting/bidtool`. The hub repo
linking all portfolio products is
`github.com/CopperConsulting/portfolio`. All GitHub work uses that
organization — never a personal account.

## AI

None. This tool has no AI, no model backend, and no Ollama
integration — verified 2026-12-06 by a case-insensitive grep for
`ollama`, `11434`, and `localhost` over the whole tree (no matches).
It reads bids from a file and prints them; nothing else.

## Sample data

`bids.csv` is **sample data only** — fictional bids written for
demonstration and testing, clearly labeled as such in the file header.
IDs, titles, agencies, dates, and amounts are invented examples in the
style of Louisiana state bids. They are not real solicitations and not
past awards.

## Files

| File | Purpose |
| --- | --- |
| `bidtool.c` | The tool (single C11 source file) |
| `bids.csv` | Bundled sample bids (labeled sample data) |
| `test-data/sample-bids.json` | Bundled sample bids in the ops JSON shape (for `--data` demos and tests) |
| `test.sh` | Test suite (build + 11 checks) |
| `Makefile` | `make`, `make test`, `make clean` |
| `Dockerfile` | Multi-stage container build (gcc → slim); serves Docker and Podman |
| `.dockerignore` | Keeps the built binary out of the container build context |
| `PROOF.md` | Actual terminal output of the compile, test, and demo runs |
