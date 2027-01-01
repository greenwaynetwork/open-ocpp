#!/bin/bash
#
# One command to check a change before pushing it.
# Used by the developers, by the CI workflows and by coding agents (see CLAUDE.md)
#
#   tools/verify.sh [quick|asan|tsan|clang|format|all]...
#
#   quick  : gcc Debug build + unit tests (default)
#   asan   : AddressSanitizer + UndefinedBehaviorSanitizer build + unit tests
#   tsan   : ThreadSanitizer build + unit tests
#   clang  : clang Release build + unit tests
#   format : clang-format check of the lines changed since the base branch
#   all    : format + quick + asan
#
# Environment:
#   BASE_REF : branch to compare with for the format check (default: origin/develop)
#   JOBS     : number of parallel jobs (default: number of CPUs)
#
# Each mode uses its own build directory (build_verify_<mode>) which is ignored
# by git and can be kept between runs to get incremental builds.

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"
BASE_REF="${BASE_REF:-origin/develop}"

GENERATOR=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR=(-G Ninja)
fi

# build_and_test <build dir name> <cmake args...>
build_and_test() {
    local build_dir="${ROOT_DIR}/$1"
    shift
    mkdir -p "${build_dir}"
    echo "==> Configuring ${build_dir}"
    cmake -S "${ROOT_DIR}" -B "${build_dir}" "${GENERATOR[@]}" -D BIN_DIR="${build_dir}/bin" "$@" >"${build_dir}/configure.log" 2>&1 ||
        { tail -n 40 "${build_dir}/configure.log"; return 1; }
    echo "==> Building ${build_dir}"
    cmake --build "${build_dir}" --parallel "${JOBS}" >"${build_dir}/build.log" 2>&1 ||
        { grep -E -B2 -A12 "error|FAILED" "${build_dir}/build.log" | head -n 120; return 1; }
    echo "==> Testing ${build_dir}"
    (cd "${build_dir}" && ctest --output-on-failure --parallel "${JOBS}")
}

run_quick() {
    build_and_test build_verify_quick -D CMAKE_BUILD_TYPE=Debug
}

run_asan() {
    local flags="-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
    UBSAN_OPTIONS="print_stacktrace=1" build_and_test build_verify_asan \
        -D CMAKE_BUILD_TYPE=Debug -D BUILD_EXAMPLES=OFF -D BUILD_SHARED_LIBRARY=OFF \
        -D CMAKE_C_FLAGS="${flags}" -D CMAKE_CXX_FLAGS="${flags}" -D CMAKE_EXE_LINKER_FLAGS="${flags}"
}

run_tsan() {
    local flags="-fsanitize=thread -fno-omit-frame-pointer"
    build_and_test build_verify_tsan \
        -D CMAKE_BUILD_TYPE=Debug -D BUILD_EXAMPLES=OFF -D BUILD_SHARED_LIBRARY=OFF \
        -D CMAKE_C_FLAGS="${flags}" -D CMAKE_CXX_FLAGS="${flags}" -D CMAKE_EXE_LINKER_FLAGS="${flags}"
}

run_clang() {
    CC=clang CXX=clang++ build_and_test build_verify_clang -D CMAKE_BUILD_TYPE=Release -D _CMAKE_TOOLCHAIN_PREFIX=llvm-
}

run_format() {
    echo "==> Checking format of the lines changed since ${BASE_REF}"
    cd "${ROOT_DIR}"
    if ! git rev-parse --verify --quiet "${BASE_REF}" >/dev/null; then
        echo "Base ref ${BASE_REF} not found, set BASE_REF to the branch to compare with" >&2
        return 1
    fi
    local base
    base="$(git merge-base "${BASE_REF}" HEAD)"
    local diff
    local status=0
    # Third party code and generated code keep their own formatting
    # The exit status is not 0 when there is a diff, and also when the formatter cannot be run
    diff="$(git clang-format --diff --extensions h,cpp "${base}" -- src examples tests)" || status=$?
    if [ -n "${diff}" ] && ! grep -q -E "^(no modified files to format|clang-format did not modify any files)" <<<"${diff}"; then
        echo "${diff}"
        echo
        echo "Format check failed: run 'git clang-format -f --extensions h,cpp ${base} -- src examples tests' to fix" >&2
        return 1
    fi
    if [ "${status}" -ne 0 ]; then
        echo "Format check failed: 'git clang-format' exited with status ${status}, is clang-format installed?" >&2
        return 1
    fi
    echo "Format OK"
}

if [ $# -eq 0 ]; then
    set -- quick
fi

for mode in "$@"; do
    case "${mode}" in
        quick) run_quick ;;
        asan) run_asan ;;
        tsan) run_tsan ;;
        clang) run_clang ;;
        format) run_format ;;
        all)
            run_format
            run_quick
            run_asan
            ;;
        *)
            sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 2
            ;;
    esac
done

echo "==> Verification OK (${*})"
