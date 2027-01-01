---
name: verify
description: Check that a change to Open OCPP builds, passes the unit tests and the sanitizers, and is correctly formatted, before it is pushed or reported as done. Use after any code change, before a push, and when asked whether CI will pass.
---

# Verify a change to Open OCPP

Run the checks from the repository root and report each one as passed, failed or not run.

1. `tools/verify.sh format` : clang-format on the lines changed since `origin/develop`
   (set `BASE_REF` for another base branch). Fix with the command it prints.
2. `tools/verify.sh quick` : gcc Debug build with `-Werror`, then all unit tests in parallel.
3. `tools/verify.sh asan` : same tests under AddressSanitizer and UBSan.
4. When the change touches threads, timers, queues, the RPC layer or the websocket
   wrappers: `tools/verify.sh tsan`. A report whose two stacks are both inside `tests/`
   is a race in the test itself; one with a frame in `src/` is a defect to fix or report.
5. When the change touches CMake files, the makefile, `deploy/` or public headers:
   `make tests-install-gcc INSTALL_PREFIX=<scratch dir>` (needs `libev-dev` and
   `libuv1-dev`), and `tools/verify.sh clang`.

A failing build prints the first errors; the full log is `build_verify_<mode>/build.log`.
To iterate on one test: `ctest --test-dir build_verify_quick -R <name> --output-on-failure`.

Rules:

- A behavior change needs a unit test that fails without it. Show that it failed before
  the fix when you report.
- Never make a check pass by skipping or deleting a test, or by turning off `-Werror`.
- Only the websocket handshake of the server is exercised on a real socket, on the loopback
  interface (`tests/websockets/test_websockets_server.cpp`). Nothing here covers TLS, the
  websocket clients, a connection between two roles or the OCPP 2.0.1 roles. When a change
  is in that code, say that it is not covered, and try it by running the matching pair of
  examples in `examples/` (a charge point against a central system, each has a README).
