#!/usr/bin/env bash
# Usage: bash tests/run_tests.sh [path-to-interpreter]
cd "$(dirname "$0")/.." || exit 1
bin=${1:-./build/interpreter}
fail=0
for t in tests/cases/*.txt; do
  if diff --strip-trailing-cr <("$bin" "$t" 2>&1) "${t%.txt}.out" >/dev/null; then
    echo "PASS $t"
  else
    echo "FAIL $t"; fail=1
  fi
done
exit $fail
