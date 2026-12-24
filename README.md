# SPSocket

SPSocket is a C++20 static library for nonblocking IPv4 TCP and UDP and
Survival Project message framing. Use the raw socket wrappers to move bytes,
or the framed APIs to send and receive complete messages from your event loop.
The framed APIs do not provide transport encryption or peer authentication.

## Build and test

From a standalone checkout, with CMake 3.20 or newer and a C++20 compiler:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Standalone builds enable tests by default (`SPSOCKET_BUILD_TESTS=ON`). The
test build looks for an installed GoogleTest package and otherwise fetches
GoogleTest v1.14.0. Set `-DSPSOCKET_BUILD_TESTS=OFF` for a build without tests
or the GoogleTest dependency. To build GoogleTest from source with the selected
toolchain, as CI does, set `-DCMAKE_DISABLE_FIND_PACKAGE_GTest=ON`.

The [CI workflow](.github/workflows/ci.yml) builds and tests these targets:

| Target | GitHub runner | CMake generator |
| --- | --- | --- |
| Linux x64 / ARM64 | `ubuntu-24.04` / `ubuntu-24.04-arm` | Ninja |
| macOS x64 / ARM64 | `macos-15-intel` / `macos-15` | Ninja |
| Windows x86 / x64 | `windows-2022` | `Visual Studio 17 2022` with `-A Win32` / `-A x64` (CMake 3.21+ for this generator) |
| Windows ARM64 | `windows-11-arm` | The runner's Visual Studio generator with `-A ARM64` |

CI also runs ASan and UBSan on Linux x64. Run `actionlint` from the repository
root to lint the workflows locally.

## Integration

Install a standalone build or extract the release archive matching your OS,
architecture, and C++ toolchain. To install from source:

```sh
cmake -S . -B build-install -DCMAKE_BUILD_TYPE=Release -DSPSOCKET_BUILD_TESTS=OFF
cmake --build build-install --config Release
cmake --install build-install --config Release --prefix /path/to/spsocket
```

Set `CMAKE_PREFIX_PATH` to the install or extracted prefix when configuring
your application. Link the static library to an existing target `my_app`:

```cmake
find_package(SPSocket CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE SPSocket::SPSocket)
```

For a local smoke test with the same compiler and architecture:

```sh
cmake -S tests/package-consumer -B build-consumer -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/spsocket
cmake --build build-consumer --config Release
ctest --test-dir build-consumer -C Release --output-on-failure --no-tests=error
```

Alternatively, add a source checkout to your parent CMake project, where
`SPSOCKET_SOURCE` is the path to the checkout:

```cmake
add_subdirectory("${SPSOCKET_SOURCE}" "${CMAKE_BINARY_DIR}/SPSocket" EXCLUDE_FROM_ALL)
target_link_libraries(my_app PRIVATE SPSocket::SPSocket)
```

The target supplies the public include path, so applications include headers
as `<SPSocket/TcpServer.hpp>`, for example. The parent build does not create
SPSocket's standalone tests or install rules. Neither integration needs
third-party libraries; on Windows the target brings in the system `ws2_32`
library. Use a matching MSVC runtime when linking a prebuilt archive.

## Choose an API

| API | Use it to |
| --- | --- |
| [`TcpSocket` and `TcpListener`](include/SPSocket/TcpSocket.hpp) | Connect, accept, or move raw stream bytes. Handle short reads and writes yourself. |
| [`ClientTcpConnection`](include/SPSocket/ClientTcpConnection.hpp) | Poll a TCP client and queue and receive framed messages. |
| [`TcpServer`](include/SPSocket/TcpServer.hpp) | Accept and service framed TCP peers in one event loop. |
| [`ServerConnection`](include/SPSocket/ServerConnection.hpp) | Parse and queue server frames over a stream you manage. This class owns no socket. |
| [`UdpSocket`](include/SPSocket/UdpSocket.hpp) | Send and poll for individual raw or framed datagrams. |
| [`Header.hpp`](include/SPSocket/Header.hpp) and [`Codec.hpp`](include/SPSocket/Codec.hpp) | Serialize headers and work with complete message frames. |
| [`Buffers.hpp`](include/SPSocket/Buffers.hpp), [`ConnectionContext.hpp`](include/SPSocket/ConnectionContext.hpp), and [`SocketError.hpp`](include/SPSocket/SocketError.hpp) | Use fixed-capacity buffers, connection bookkeeping, or socket diagnostics directly. |

## Poll a TCP server

This example binds only to loopback and lets the OS choose the port:

```cpp
#include <SPSocket/TcpServer.hpp>

#include <iostream>

bool start_server(sps::TcpServer& server) {
    server.on_message = [](std::uintptr_t, std::span<const std::uint8_t> frame) {
        std::cout << "Received " << frame.size() << " bytes including the header\n";
    };
    if (!server.open("127.0.0.1", 0)) return false;
    std::cout << "Listening on port " << server.local_port() << '\n';
    return true;
}
```

Keep the server alive and call `server.tick()` on each event-loop iteration.
Callbacks run inline. Copy any callback view you need later, and defer
operations such as `send()` or `close()` until `tick()` returns.

With a `ClientTcpConnection`, call `tick()` to finish connecting and service
I/O. Drain `receive()` even if you use `on_message`; the hook does not remove
frames from the receive queue. A successful send is not a delivery receipt:
TCP data can remain queued, and UDP reports whether the OS accepted the send.
On `UdpSocket`, use `on_socket_error` for native I/O failures and `on_error`
for rejected frames. An idle receive poll does not fire either callback.

Each raw TCP read or write requests at most `INT_MAX` bytes from the start of
the span. Advance by the number of bytes transferred. UDP still sends or
rejects whole datagrams. If `TcpServerOptions::seed_states_from_socket` is
enabled, the initial 32-bit wire state uses the low 32 bits of the accepted
native handle. Peer IDs and socket operations still use the full handle.

## Release automation

Release Please updates `version.txt`, the manifest, and the changelog in its
release PR. Merging the PR creates a draft and a `v<version>` tag. The release
workflow checks out the release SHA and publishes the draft only after all
seven versioned archives pass the build, CTest, and relocated install smoke
test checks and are attached. The sanitizer job must pass too. If packaging
fails, the release stays a draft; rerun the failed jobs in the same run.

Release Please uses the built-in `GITHUB_TOKEN`; no GitHub App, PAT, or custom
secret is required. Keep the default token permissions read-only. The release
job requests the write permissions it needs, but those permissions do not
enable PR creation on their own. A repository administrator must enable
**Allow GitHub Actions to create and approve pull requests** under
[Settings → Actions → General → Workflow permissions](https://github.com/spgame-io/SPSocket/settings/actions).
If organization policy locks the setting, an organization administrator must
allow it first.

If Release Please fails because Actions is not permitted to create PRs, enable
the setting and rerun the failed job. The action may already have pushed its
release branch; leave that branch in place. On the generated release PR, select
**Approve workflows to run** and wait for CI before merging. Release packaging
runs in the same workflow and does not rely on a tag-triggered run.

## Benchmarks

With Ninja installed, configure a release build with tests disabled:

```sh
cmake -S . -B build-bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSPSOCKET_BUILD_TESTS=OFF -DSPSOCKET_BUILD_BENCHMARKS=ON
cmake --build build-bench
./build-bench/SPSocket_benchmarks
```

The executable reports throughput for the codec and framed stream parser. On
non-Windows builds it also reports raw TCP loopback throughput and round-trip
latency. See [`benchmarks/socket_bench.cpp`](benchmarks/socket_bench.cpp) for the
timed operations and units.
