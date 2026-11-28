#!/usr/bin/env bash
# Doxygen HTML reference of the vide headers; any doxygen warning fails it (WARN_AS_ERROR in doc/doxygen.in)
#
# Usage: cicd/docs.sh [build-dir] [html-dir]
#   build-dir  default: build/doc
#   html-dir   copy of the generated HTML; default: none, the output stays in <build-dir>/doc/html
# Needs Doxygen, CMake, Ninja and a C++ compiler (CMake checks one, nothing is compiled)

set -euo pipefail

source_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build_dir=$(realpath -m "${1:-$source_dir/build/doc}")
html_dir=${2:+$(realpath -m "$2")}

if ! command -v doxygen >/dev/null; then
	echo "docs.sh: doxygen not found" >&2
	exit 1
fi

cmake -S "$source_dir" -B "$build_dir" -G Ninja \
		-DVIDE_BUILD_DOC=ON \
		-DVIDE_BUILD_TESTS=OFF \
		-DVIDE_BUILD_SANDBOX=OFF \
		-DVIDE_INSTALL=OFF
cmake --build "$build_dir" --target doc

if [[ -n $html_dir ]]; then
	rm -rf "$html_dir"
	mkdir -p "$(dirname "$html_dir")"
	cp -r "$build_dir/doc/html" "$html_dir"
fi
