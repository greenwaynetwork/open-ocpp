# Open OCPP

C++17 implementation of OCPP 1.6 and 2.0.1 (WebSocket/JSON only) for the Charge Point,
Central System and Local Controller roles. This repository is a fork of
`c-jimenez/open-ocpp`; the default branch is `develop` and pull requests target it.

## Verify a change

```bash
tools/verify.sh            # gcc Debug build + unit tests (incremental, ~8 min from scratch)
tools/verify.sh format     # clang-format check of the lines changed since origin/develop
tools/verify.sh asan       # AddressSanitizer + UBSan build + unit tests
tools/verify.sh tsan       # ThreadSanitizer build + unit tests (see the Threads rule below)
tools/verify.sh all        # format + quick + asan : run this before pushing
```

Each mode keeps its own `build_verify_<mode>/` directory (ignored by git). Run one test
with `ctest --test-dir build_verify_quick -R test_rpc --output-on-failure` or run the
binary directly, e.g. `build_verify_quick/tests/rpc/test_rpc -tc="<test case name>"` (doctest).

The `makefile` targets documented in `README.md` (`make gcc`, `make tests-gcc`, ...) are
what the CI runs; they use `build_gcc_native/` and `build_clang_native/`.

A change is done when `tools/verify.sh all` passes and a unit test covers it. Say so
plainly when a check was not run.

## Layout

- `src/websockets` : wrapper around libwebsockets (client and server)
- `src/rpc` : OCPP-J RPC layer (framing, call/response matching, timeouts)
- `src/messages`, `src/types` : shared message and type helpers
- `src/ocpp16/{chargepoint,centralsystem,localcontroller}` : OCPP 1.6 roles (hand written,
  full behavior for the charge point)
- `src/ocpp20/...` : OCPP 2.0.1 roles. Messages only: no behavior is implemented, the user
  application implements it in the events handlers
- `src/tools` : database (SQLite), helpers (timers, queues, thread pool), log, x509
- `tests` : doctest unit tests, with stubs in `tests/stubs`. Only OCPP 1.6 charge point
  managers, rpc and tools are covered. There is no test for the OCPP 2.0.1 code, the
  message converters, the central system or the local controller. Only
  `tests/websockets/test_websockets_server.cpp` opens a real socket (loopback, fixed port)
- `examples` : runnable charge points, central systems and local controllers
- `schemas` : OCPP JSON schemas, loaded at run time to validate messages
- `3rdparty` : vendored libwebsockets, SQLite, rapidjson, doctest

## Rules that are easy to get wrong

- **Generated code.** `src/ocpp20/messages`, `src/ocpp20/types` and the proxy/handler
  classes of the OCPP 2.0.1 roles are generated from `schemas/ocpp20` by
  `tools/json2cpp/json2cpp.py`. Change the Jinja templates in `tools/json2cpp/templates`
  and regenerate, never the output:
  `python3 tools/json2cpp/json2cpp.py -i schemas/ocpp20 -o <empty dir> -v ocpp20`,
  then run `clang-format -i` on the result and copy it over `src/ocpp20`.
- **Warnings are errors** (`-Wall -Wextra -Werror`) for gcc and clang. Both must build.
- **Format.** `.clang-format` must not be modified. Format only the lines you change
  (`git clang-format -f --extensions h,cpp origin/develop -- src examples tests`).
- **Doxygen** comment on every interface, class and method. Comment style of the file:
  `/** @brief ... */`, and `// Comment` lines describing each step of a function.
- **Vendored libwebsockets carries local patches** (proxy CONNECT host name, async DNS
  CNAME recursion limit, backported fixes for CVE-2025-11677 and CVE-2025-11678). List
  them with `git log -- 3rdparty/libwebsockets` and re-apply them when updating the library.
- **Tests write their files under `TEST_TMP_DIR`** (a macro pointing inside the build
  tree), one file per test executable, so that `ctest -j` works. Never use a fixed
  `/tmp` path.
- **Threads.** Callbacks come from the libwebsockets service thread, the RPC receive
  thread, the timer pool thread and the worker pool. Anything shared between them and the
  user's API calls needs a lock or an atomic; check with `tools/verify.sh tsan`. That mode
  still fails on races located in the tests themselves (`test_rpc`, `test_timers`,
  `test_workerthreadpool`) : a report with a frame in `src/` is the one to act on.
- **Two protocol versions share the code.** A fix in `src/ocpp16` often has a twin in
  `src/ocpp20` (and in the OCPP 1.6 maintenance branch `develop16` upstream).

## References

The OCPP 1.6 specification, errata and security whitepaper are in `doc/`. Behavior must
follow them; cite the section when a change depends on one.
