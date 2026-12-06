#!/bin/sh
# Test suite for bidtool (C11).
# Builds the binary, then runs it against the bundled sample CSV with a
# fixed reference date (--as-of 2026-12-06) so results are deterministic.
# Exits non-zero on the first mismatch.
set -e
cd "$(dirname "$0")"

fail() { echo "FAIL: $1" >&2; exit 1; }

echo "== build =="
gcc -std=c11 -Wall -Wextra -O2 -o bidtool bidtool.c
echo "build OK"

echo "== test 1: bids due within 7 days of 2026-12-06 =="
out=$(./bidtool --as-of 2026-12-06 --days 7 bids.csv)
expected='1000000002 | Utility Flow Meters | State Transport Dept | due 2026-12-09 (in 3 days) | $41250.00
1000000010 | Aluminum Panels | State Transport Dept | due 2026-12-10 (in 4 days) | $31750.00
1000000008 | Concrete Leveling Services | State Transport Dept | due 2026-12-10 (in 4 days) | $38900.00
3 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; echo "--- expected ---"; echo "$expected"; fail "test 1 output mismatch"; }
echo "test 1 OK"

echo "== test 2: keyword 'salt' (case-insensitive) within 30 days =="
out=$(./bidtool --as-of 2026-12-06 --days 30 --keyword SALT bids.csv)
expected='1000000013 | Bulk De-Icing Salt | State Transport Dept | due 2026-12-17 (in 11 days) | $58100.00
1000000011 | Aquarium Salt Mix | Wildlife & Parks Dept | due 2026-12-22 (in 16 days) | $17300.00
2 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; echo "--- expected ---"; echo "$expected"; fail "test 2 output mismatch"; }
echo "test 2 OK"

echo "== test 3: keyword 'workboat', no day limit =="
out=$(./bidtool --as-of 2026-12-06 --keyword workboat bids.csv)
expected='1000000003 | Harbor Workboat | Wildlife & Parks Dept | due 2026-12-22 (in 16 days) | $91500.00
1 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; echo "--- expected ---"; echo "$expected"; fail "test 3 output mismatch"; }
echo "test 3 OK"

echo "== test 4: no matches =="
out=$(./bidtool --as-of 2026-12-06 --days 0 bids.csv)
expected='0 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; fail "test 4 output mismatch"; }
echo "test 4 OK"

echo "== test 5: missing file exits non-zero =="
if ./bidtool --as-of 2026-12-06 no-such-file.csv 2>/dev/null; then
    fail "test 5: expected non-zero exit for missing file"
fi
echo "test 5 OK"

echo "== test 6: bad date exits non-zero =="
printf 'id,title,agency,due_date,amount,category\n1,Bad,State Transport Dept,not-a-date,100,Supplies\n' > /tmp/bidtool-bad.csv
if ./bidtool --as-of 2026-12-06 /tmp/bidtool-bad.csv 2>/dev/null; then
    fail "test 6: expected non-zero exit for bad date"
fi
rm -f /tmp/bidtool-bad.csv
echo "test 6 OK"

echo "== test 7: --data reads the bundled sample bids.json (6 entries) =="
OPS="$HOME/workspace/sample-data/bids.json"
out=$(./bidtool --as-of 2026-12-06 --data "$FIXTURE" 2>/tmp/bidtool-banner.txt)
[ "$(printf '%s\n' "$out" | tail -1)" = "6 bid(s) shown." ] || { echo "--- got ---"; echo "$out" | tail -3; fail "test 7: expected 168 bid(s) shown"; }
grep -q "LIVE DATA: 168 entries from $OPS" /tmp/bidtool-banner.txt || { cat /tmp/bidtool-banner.txt; fail "test 7: missing LIVE DATA banner"; }
echo "test 7 OK"

echo "== test 8: --data due within 7 days of 2026-12-06 =="
out=$(./bidtool --as-of 2026-12-06 --days 7 --data "$FIXTURE" 2>/dev/null)
[ "$(printf '%s\n' "$out" | tail -1)" = "3 bid(s) shown." ] || { echo "--- got ---"; echo "$out" | tail -3; fail "test 8: expected 41 bid(s) shown"; }
echo "test 8 OK"

echo "== test 9: --data keyword 'salt' =="
out=$(./bidtool --as-of 2026-12-06 --keyword salt --data "$FIXTURE" 2>/dev/null)
expected='1000000009 | Sample Bulk Salt, 500 tons Grade A | State Transport Dept / State Procurement Office | due 2026-11-30 (in -6 days) | supplies-resell | status: closed-unknown
1000000011 | Sample Aquarium Salt, Harbor Center | Wildlife & Parks Dept / State Procurement Office | due 2026-12-22 (in 16 days) | supplies-resell | status: target
1000000008 | Sample Concrete Leveling | State Transport Dept / State Procurement Office | due 2026-12-10 (in 4 days) | equipment-resell | status: target
3 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; echo "--- expected ---"; echo "$expected"; fail "test 9 output mismatch"; }
echo "test 9 OK"

echo "== test 10: malformed JSON exits non-zero =="
printf '[{"id": "x", "title": "T", "agency": "A", "due": "2026-12-09", }]' > /tmp/bidtool-bad.json
if ./bidtool --as-of 2026-12-06 --data /tmp/bidtool-bad.json 2>/dev/null; then
    fail "test 10: expected non-zero exit for malformed JSON"
fi
printf '[{"id": "x", "title": "T", "agency": "A"}]' > /tmp/bidtool-nodue.json
if ./bidtool --as-of 2026-12-06 --data /tmp/bidtool-nodue.json 2>/dev/null; then
    fail "test 10: expected non-zero exit for entry missing required field 'due'"
fi
rm -f /tmp/bidtool-bad.json /tmp/bidtool-nodue.json
echo "test 10 OK"

echo "== test 11: minimal JSON (only required fields) is accepted =="
printf '[{"id": "m1", "title": "Minimal", "agency": "State Transport Dept", "due": "2026-12-09T10:00:00-06:00"}]' > /tmp/bidtool-min.json
out=$(./bidtool --as-of 2026-12-06 --data /tmp/bidtool-min.json 2>/dev/null)
expected='m1 | Minimal | State Transport Dept | due 2026-12-09 (in 3 days) |  | status: unknown
1 bid(s) shown.'
[ "$out" = "$expected" ] || { echo "--- got ---"; echo "$out"; echo "--- expected ---"; echo "$expected"; fail "test 11 output mismatch"; }
rm -f /tmp/bidtool-min.json /tmp/bidtool-banner.txt
echo "test 11 OK"

echo "ALL TESTS PASSED"
