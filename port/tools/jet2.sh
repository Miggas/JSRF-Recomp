#!/bin/bash
# port/tools/jet2.sh -- the Jet2 decompilation the port is built from, kept out of this repository.
#
#   jet2.sh fetch   make port/jet2 a checkout of Jet2 at the commit in port/JET2_COMMIT with
#                   port/jet2.patch applied (the port's changes), unless it already is
#   jet2.sh patch   write port/jet2.patch from the changes made in port/jet2 (after editing it)
#
# Jet2 (github.com/2Jet2Set/Jet2) is fetched from upstream rather than kept here: some of its
# files are Microsoft's libraries as decompiled, and this repository does not redistribute them.
# The patch has no context lines, so it quotes as little of Jet2 as it can; it applies to the
# pinned commit only (git apply --unidiff-zero).
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
J="$HERE/jet2"
URL=${JET2_URL:-https://github.com/2Jet2Set/Jet2}
COMMIT=$(tr -d ' \r\n' < "$HERE/JET2_COMMIT")
PATCH="$HERE/jet2.patch"
STAMP="$J/.jsrf_port_stamp"

want_stamp() { echo "$COMMIT $(sha1sum < "$PATCH" | cut -d' ' -f1)"; }

# the checkout's own changes, as a patch (new files included)
local_diff() {
	git -C "$J" add -N src >/dev/null 2>&1 || true
	git -C "$J" diff --unified=0 --no-color --no-ext-diff -- src
}

norm() { grep -v '^index ' || true; }

case "$1" in
fetch)
	if [ -f "$STAMP" ] && [ "$(cat "$STAMP")" = "$(want_stamp)" ]; then exit 0; fi
	if [ -d "$J" ]; then
		# replaced only if what it holds is what was applied: edits not in the patch would be lost
		if [ ! -d "$J/.git" ] || [ ! -f "$J/.jsrf_port_applied" ] \
		   || ! diff -q <(local_diff | norm) <(norm < "$J/.jsrf_port_applied") >/dev/null; then
			echo "port/jet2 holds changes that are not in port/jet2.patch (or is not a Jet2 checkout)."
			echo "Run port/tools/jet2.sh patch to keep them, or delete port/jet2 to start over."
			exit 1
		fi
		rm -rf "$J"
	fi
	echo "fetching Jet2 at $COMMIT"
	git clone -q "$URL" "$J"
	git -C "$J" -c advice.detachedHead=false checkout -q "$COMMIT"
	git -C "$J" apply --unidiff-zero --whitespace=nowarn "$PATCH"
	cp "$PATCH" "$J/.jsrf_port_applied"
	want_stamp > "$STAMP"
	echo "Jet2 ready, with the port's changes ($(grep -c '^diff ' "$PATCH") files)"
	;;
patch)
	[ -d "$J/.git" ] || { echo "no checkout at port/jet2 (run port/tools/jet2.sh fetch)"; exit 1; }
	local_diff > "$PATCH"
	cp "$PATCH" "$J/.jsrf_port_applied"
	want_stamp > "$STAMP"
	echo "port/jet2.patch: $(grep -c '^diff ' "$PATCH") files"
	;;
*)
	echo "usage: $0 fetch | patch"
	exit 1
	;;
esac
