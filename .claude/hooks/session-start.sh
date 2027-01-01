#!/bin/bash
#
# SessionStart hook for Claude Code cloud sessions.
# Makes sure that the tools needed by tools/verify.sh are installed so that a
# session can build, test and check the format of the code without any setup.
#
# All the library dependencies but OpenSSL are vendored in 3rdparty/, so there
# is no dependency download : only the missing toolchain packages are installed.

set -euo pipefail

# Only for cloud sessions : never install packages on a developer's machine
if [ "${CLAUDE_CODE_REMOTE:-}" != "true" ]; then
    exit 0
fi

cd "${CLAUDE_PROJECT_DIR:-.}"

# Install only what is missing (the container state is cached after the hook)
missing=()
need_cmd() { command -v "$1" >/dev/null 2>&1 || missing+=("$2"); }
need_pkg() { dpkg -s "$1" >/dev/null 2>&1 || missing+=("$1"); }

need_cmd cmake cmake
need_cmd make make
need_cmd ninja ninja-build
need_cmd g++ g++
need_cmd clang++ clang
need_cmd clang-format clang-format
need_cmd git-clang-format clang-format
need_cmd pkg-config pkg-config
need_pkg libssl-dev
# Needed by the installation test (make tests-install-gcc)
need_pkg libev-dev
need_pkg libuv1-dev
# Needed by the OCPP 2.0.1 code generator (tools/json2cpp)
need_pkg python3-jinja2

if [ ${#missing[@]} -gt 0 ]; then
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends "${missing[@]}"
fi
