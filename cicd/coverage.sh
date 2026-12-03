#!/usr/bin/env bash
# Line and branch coverage of the vide headers by the unit tests: instrumented build, ctest, gcovr report
#
# Usage: cicd/coverage.sh [build-dir] [report-dir]
#   build-dir   default: build/coverage
#   report-dir  default: <build-dir>/report; index.html (browsable), coverage.xml (Cobertura), summary.md
# Needs GCC, CMake, Ninja, LLD and gcovr ("pip install gcovr"). JOBS caps parallelism, default 4: one
# compile peaks around 1.5 GB of RAM

set -euo pipefail

source_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build_dir=$(realpath -m "${1:-$source_dir/build/coverage}")
report_dir=$(realpath -m "${2:-$build_dir/report}")
jobs=${JOBS:-12}

if ! command -v gcovr >/dev/null; then
	echo "coverage.sh: gcovr not found" >&2
	exit 1
fi

# Debug: -O0 keeps the line mapping exact
cmake -S "$source_dir" -B "$build_dir" -G Ninja \
		-DCMAKE_BUILD_TYPE=Debug \
		-DCMAKE_LINKER_TYPE=LLD \
		-DVIDE_COVERAGE=ON \
		-DVIDE_BUILD_SANDBOX=OFF \
		-DVIDE_BUILD_DOC=OFF
cmake --build "$build_dir" --parallel "$jobs"

# Counters accumulate across runs
find "$build_dir" -name '*.gcda' -delete
# Compile-fail and package tests run no vide code, only nested builds
ctest --test-dir "$build_dir" --parallel "$jobs" --output-on-failure \
		--exclude-regex '^(test_compile_fail_|test_cmake_config_module$)'

rm -rf "$report_dir"
mkdir -p "$report_dir"
# --merge-lines: one count per source line, not one per template instance
gcovr --root "$source_dir" --object-directory "$build_dir" -j "$jobs" \
		--filter "$source_dir/include/vide/" \
		--exclude "$source_dir/include/vide/external/" \
		--merge-lines \
		--exclude-throw-branches \
		--exclude-unreachable-branches \
		--html-nested "$report_dir/index.html" \
		--html-title "vide coverage" \
		--cobertura "$report_dir/coverage.xml" \
		--markdown-summary "$report_dir/summary.md" \
		--print-summary
