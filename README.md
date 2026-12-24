# SPSocket

SPSocket is a C++20 static library for nonblocking IPv4 TCP and UDP and
Survival Project message framing. Use the raw socket wrappers to move bytes,
or the framed APIs to send and receive complete messages from your event loop.
The framed APIs do not provide transport encryption or peer authentication.
See [client DLL recovery status](RECOVERY.md) for coverage and known gaps.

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
or the GoogleTest dependency. The [CI workflow](.github/workflows/ci.yml)
builds and tests on Linux, macOS, and Windows.

## Integration

Add a checkout to your parent CMake project and link the library target.
In this example, `SPSOCKET_SOURCE` is the path to the checkout, and `my_app` is
an existing target:

```cmake
add_subdirectory("${SPSOCKET_SOURCE}" "${CMAKE_BINARY_DIR}/SPSocket" EXCLUDE_FROM_ALL)
target_link_libraries(my_app PRIVATE SPSocket::SPSocket)
```

The target supplies the public include path, so applications include headers
as `<SPSocket/TcpServer.hpp>`, for example. The parent build does not create
SPSocket's standalone tests. No third-party library is needed to link SPSocket.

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
