# SPSocket

Clean-room C++20 implementation of the recovered `IOSocketDLL` transport and
message layer for the Survival Project rewrite.

`IOSocketDLL.dll` is the original proprietary Windows socket/message helper, not
a protocol definition. SPSocket implements the recovered behavior in portable
source and never links, loads, or ships the original DLL.

## Target

- `SPSocket::SPSocket` (`include/SPSocket/`): message header, MD5 checksum,
  byte transforms, state progression, server connection state, and native
  client TCP connection.
- Platform-neutral codec/connection state is independent of Winsock and Boost.
- The server-side connection state machine is deliberately transport-agnostic:
  a server event loop supplies bytes and drains outbound frames.

## Integration

Add this repository as a pinned submodule or point `SPSOCKET_SOURCE` at its
checkout, then:

```cmake
add_subdirectory("${SPSOCKET_SOURCE}" "${CMAKE_BINARY_DIR}/SPSocket" EXCLUDE_FROM_ALL)
target_link_libraries(target PRIVATE SPSocket::SPSocket)
```

## Evidence and Coverage

The recovered constants and transforms are documented in `docs/evidence.md`;
implemented versus pending behavior is tracked in `docs/api-coverage.md`, and
the export-by-export client DLL audit is in `docs/client-dll-audit.md`.
This is an incremental recovery, not yet a full export-for-export clone of the
protected client DLL. Do not commit original DLLs, raw captures, or decompiler
output here.

## CI, Security, and Benchmarks

GitHub Actions runs cross-platform build/tests (`ci.yml`), ASan/UBSan
(`ci.yml`), CodeQL (`codeql.yml`), secret and dependency scans (`security.yml`),
and socket/codec benchmarks (`benchmark.yml`). Local benchmark build:

```sh
cmake -S . -B build-bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSPSOCKET_BUILD_TESTS=OFF -DSPSOCKET_BUILD_BENCHMARKS=ON
cmake --build build-bench
./build-bench/SPSocket_benchmarks
```
