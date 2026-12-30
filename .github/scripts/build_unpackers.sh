#!/usr/bin/env bash
# Build every experiment unpacker in unpack/exps against the given UCESB folder,
# and name the ones that fail.
set -uo pipefail

export UCESB_BASE_DIR="$1"
export CXXFLAGS=-U_FORTIFY_SOURCE # see build_ucesb.sh
export LOGS
LOGS="$(mktemp -d)"
cd "$(dirname "$0")/../../unpack/exps" || exit 1

# lisa, lisaext, lisafast, jikken, pareeksha, shiyan: LISA experiments, left to the LISA team.
# NovTest: needs unpack/common/vme_caen_v792.spec, which is not in the repository.
# template: a starting point to copy, not an experiment.
skip=" lisa lisaext lisafast jikken pareeksha shiyan NovTest template "

experiments=()
for makefile in */Makefile; do
    experiment="${makefile%/Makefile}"
    [[ "$skip" == *" $experiment "* ]] || experiments+=("$experiment")
done

printf '%s\n' "${experiments[@]}" | xargs -P "$(nproc)" -I{} sh -c '
    if make -C {} > "$LOGS/{}.log" 2>&1; then echo "ok      {}"; else echo "FAILED  {}"; touch "$LOGS/{}.failed"; fi'

status=0
for experiment in "${experiments[@]}"; do
    [ -e "$LOGS/$experiment.failed" ] || continue
    status=1
    echo "::error::The $experiment unpacker does not build"
    echo "::group::Last lines of the $experiment build"
    tail -n 40 "$LOGS/$experiment.log"
    echo "::endgroup::"
done
exit $status
