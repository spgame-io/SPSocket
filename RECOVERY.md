# Client DLL recovery status

SPSocket is a portable source library, not a drop-in replacement for the
32-bit Windows `IOSocketDLL.dll`. “Implemented” below means the working tree
has a portable counterpart. It does not mean the behavior matches the DLL.

The reference is `SPGENS/iosocketdll.dll`, SHA-256
`6bed5c8d038f8a4686ce619d7ad88c8b51da3b2473a982eca763562a825c9db6`.
The PE export table has 115 named entries at 113 distinct RVAs. All ordinals,
RVAs, and functional method names matched the historical inventory in
`5645e4a:docs/client-dll-audit.md`. REA's section inspection and standard
disassembly did not establish the original function bodies or runtime behavior.

| DLL export family | Functional entries | Portable counterpart | Still unverified or intentionally different |
| --- | ---: | --- | --- |
| `CGenericMessage` | 9 | [`Header.hpp`](include/SPSocket/Header.hpp), [`Codec.hpp`](include/SPSocket/Codec.hpp) | Header and frame operations are implemented; exact `CheckError` behavior outside the covered cases is unverified. |
| `CGenericSocket` | 3 | [`TcpSocket.hpp`](include/SPSocket/TcpSocket.hpp), [`SocketError.hpp`](include/SPSocket/SocketError.hpp) | Socket lifetime and diagnostics exist; original initialization and error side effects are unverified. |
| `CClientTCPSocket` | 17 | [`ClientTcpConnection`](include/SPSocket/ClientTcpConnection.hpp) | Polling replaces `EvaluateSocket`. Original event order, failure results, and blocked-write behavior are unverified. |
| `CServerTCPSocket` | 8 | [`TcpServer`](include/SPSocket/TcpServer.hpp), [`ServerConnection`](include/SPSocket/ServerConnection.hpp) | Polling replaces `EvaluateSocket`. Original event order and failure behavior are unverified. Handle-based state initialization is optional. |
| `CUDPSocket` | 14 | [`UdpSocket`](include/SPSocket/UdpSocket.hpp) | Native I/O errors and frame errors use separate callbacks. Original datagram limits, endpoint tracking, and diagnostic side effects are unverified. |
| `CClientObject` | 16 | [`ConnectionContext`](include/SPSocket/ConnectionContext.hpp) | State and message count are live on `TcpServer` peers. Its fixed-size buffers are separate from the framed queues. Original reset, validity, and message-count boundaries are unverified. |
| `RecvBuffer` | 7 | [`RecvBuffer`](include/SPSocket/Buffers.hpp) | Original short-read, capacity, and pointer semantics are unverified. |
| `SendBuffer` | 8 | [`SendBuffer`](include/SPSocket/Buffers.hpp) | The blocked flag is caller-managed. Original capacity and blocked-send semantics are unverified. |
| **Total** | **82** | | |

The other 33 entries are constructors, destructors, assignment operators, and
vtables, including all entries for `CGenericRcvMsg`. The portable project does
not reproduce their C++ ABI, layout, or Windows window-message interface.

The transport tests exercise SPSocket's own behavior. They do not load the DLL.
To verify more behavior against the original, compare existing Windows
reference traces for UDP size and error handling, TCP connect and close event
order, and buffer and message-count boundaries. Keep original DLLs and raw
captures out of this repository.
