# Client DLL Audit

Source: `/Users/oscarlaw/Desktop/old_spgame_client/SPGENS/iosocketdll.dll`

- Size: 74752 bytes
- SHA-256: `6bed5c8d038f8a4686ce619d7ad88c8b51da3b2473a982eca763562a825c9db6`
- PE export table entries: 115
- Static image: the client DLL is packed/protected; export names and addresses
  are readable from the PE export table, but the on-disk functions are not
  directly recoverable line by line. Behavior checks use the runtime-loaded
  client image and wire captures, and only recovered behavior is implemented.

## Verdict

**Not fully recovered.** The audit below is export by export. SPSocket currently
covers the recovered wire core and TCP connection behavior, not the complete
class surface or every DLL export. Status counts: ABI only: 33, Missing: 36, Partial: 42, Recovered: 4.

Status meanings:

- **Recovered**: clean-room behavior implemented and tested in SPSocket.
- **Partial**: behavior is split across SPSocket connection/codec classes or only
  the protocol core is covered; no API-identical class exists.
- **Missing**: no equivalent recovered yet.
- **ABI only**: compiler-generated constructor/destructor/assignment/vtable
  entries; intentionally not reproduced by the portable API.

| # | RVA | Original class | Export method | Status | Audit note |
|---:|---:|---|---|---|---|
| 1 | `0x19a0` | `CClientObject` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 2 | `0x10a0` | `CClientObject` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 3 | `0x1000` | `CClientObject` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 4 | `0x1560` | `CClientTCPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 5 | `0x1b90` | `CClientTCPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 6 | `0x2380` | `CGenericMessage` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 7 | `0x13c0` | `CGenericRcvMsg` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 8 | `0x1730` | `CServerTCPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 9 | `0x2800` | `CServerTCPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 10 | `0x17f0` | `CUDPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 11 | `0x3070` | `CUDPSocket` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 12 | `0x13c0` | `RecvBuffer` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 13 | `0x1430` | `SendBuffer` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 14 | `0x3840` | `SendBuffer` | `ctor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 15 | `0x1150` | `CClientObject` | `dtor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 16 | `0x1c10` | `CClientTCPSocket` | `dtor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 17 | `0x2820` | `CServerTCPSocket` | `dtor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 18 | `0x30d0` | `CUDPSocket` | `dtor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 19 | `0x3860` | `SendBuffer` | `dtor` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 20 | `0x1a60` | `CClientObject` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 21 | `0x1610` | `CClientTCPSocket` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 22 | `0x12a0` | `CGenericMessage` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 23 | `0x1300` | `CGenericRcvMsg` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 24 | `0x1270` | `CGenericSocket` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 25 | `0x1760` | `CServerTCPSocket` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 26 | `0x1880` | `CUDPSocket` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 27 | `0x13d0` | `RecvBuffer` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 28 | `0x1480` | `SendBuffer` | `assign` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 29 | `0x50b0` | `CClientObject` | `vtable` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 30 | `0x50b8` | `CClientTCPSocket` | `vtable` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 31 | `0x50d4` | `CServerTCPSocket` | `vtable` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 32 | `0x50ec` | `CUDPSocket` | `vtable` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 33 | `0x50b4` | `SendBuffer` | `vtable` | ABI only | Original C++ ABI/vtable/copy surface; intentionally not reproduced by the portable clean-room API. |
| 34 | `0x1e10` | `CClientTCPSocket` | `BufferSendLoop` | Partial | Nonblocking ClientTcpConnection tick loop replaces the Winsock message loop; not API-identical. |
| 35 | `0x2cb0` | `CServerTCPSocket` | `BufferSendLoop` | Partial | ServerConnection handles framing/queue; Asio owns async readiness and TcpMessageHandler owns dispatch. |
| 36 | `0x23a0` | `CGenericMessage` | `CheckCheckSum` | Recovered | Implemented in SPSocket Codec/MessageHeader and covered by tests. |
| 37 | `0x2390` | `CGenericMessage` | `CheckError` | Missing | No equivalent recovered. |
| 38 | `0x24d0` | `CGenericSocket` | `CheckSocketError` | Partial | Mapped to SPSocket TcpSocket; no original socket-error API. |
| 39 | `0x2220` | `CClientTCPSocket` | `CheckValidMsg` | Partial | Header/transform/checksum/state checks exist in ClientTcpConnection; CClientObject state rules not fully recovered. |
| 40 | `0x2f70` | `CServerTCPSocket` | `CheckValidMsg` | Partial | ServerConnection feed validates frame/transform/state; CClientObject state rules not fully recovered. |
| 41 | `0x3470` | `CUDPSocket` | `CheckValidMsg` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 42 | `0x3870` | `SendBuffer` | `ClearBuffer` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 43 | `0x1df0` | `CClientTCPSocket` | `CloseClientTCP` | Partial | Mapped to ClientTcpConnection/TcpSocket lifecycle; original Winsock async interface absent. |
| 44 | `0x2980` | `CServerTCPSocket` | `CloseServerTCP` | Missing | No SPSocket listener/Winsock event integration; server still uses Boost.Asio accept loop. |
| 45 | `0x24c0` | `CGenericSocket` | `CloseSocket` | Partial | Mapped to SPSocket TcpSocket; no original socket-error API. |
| 46 | `0x3220` | `CUDPSocket` | `CloseUDP` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 47 | `0x1200` | `CClientObject` | `Delete` | Missing | CClientObject lifecycle and state container are not recovered. |
| 48 | `0x3990` | `SendBuffer` | `DequeueData` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 49 | `0x2480` | `CGenericMessage` | `EncryptMsg` | Recovered | Implemented in SPSocket Codec/MessageHeader and covered by tests. |
| 50 | `0x38a0` | `SendBuffer` | `EnqueueData` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 51 | `0x20c0` | `CClientTCPSocket` | `EvaluateSocket` | Partial | Nonblocking ClientTcpConnection tick loop replaces the Winsock message loop; not API-identical. |
| 52 | `0x29a0` | `CServerTCPSocket` | `EvaluateSocket` | Missing | No SPSocket listener/Winsock event integration; server still uses Boost.Asio accept loop. |
| 53 | `0x1330` | `RecvBuffer` | `GetBufferPtr` | Missing | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 54 | `0x37d0` | `RecvBuffer` | `GetCurBufferSize` | Partial | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 55 | `0x1350` | `RecvBuffer` | `GetCurTotalSize` | Partial | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 56 | `0x3680` | `CUDPSocket` | `GetMyIP` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 57 | `0x13f0` | `SendBuffer` | `GetQueuePtr` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 58 | `0x2350` | `CClientTCPSocket` | `GetRcvClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 59 | `0x1410` | `CClientObject` | `GetRcvMsgCount` | Missing | CClientObject lifecycle and state container are not recovered. |
| 60 | `0x13b0` | `RecvBuffer` | `GetRcvMsgPtr` | Missing | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 61 | `0x1290` | `CClientObject` | `GetRcvServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 62 | `0x3740` | `CUDPSocket` | `GetRcvState` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 63 | `0x3640` | `CUDPSocket` | `GetRecentIPPort` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 64 | `0x1990` | `CClientObject` | `GetRecvBuffer` | Missing | CClientObject lifecycle and state container are not recovered. |
| 65 | `0x3940` | `SendBuffer` | `GetRestCnt` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 66 | `0x1980` | `CClientObject` | `GetSendBuffer` | Missing | CClientObject lifecycle and state container are not recovered. |
| 67 | `0x3aa0` | `CGenericMessage` | `GetSize` | Partial | Header field access exists via MessageHeader; no CGenericMessage class. |
| 68 | `0x2340` | `CClientTCPSocket` | `GetSndClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 69 | `0x1260` | `CClientObject` | `GetSndServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 70 | `0x3750` | `CUDPSocket` | `GetSndState` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 71 | `0x1970` | `CClientObject` | `GetSocket` | Missing | CClientObject lifecycle and state container are not recovered. |
| 72 | `0x1550` | `CClientTCPSocket` | `GetSocket` | Partial | Mapped to ClientTcpConnection/TcpSocket lifecycle; original Winsock async interface absent. |
| 73 | `0x23e0` | `CGenericMessage` | `GetState` | Partial | Header field access exists via MessageHeader; no CGenericMessage class. |
| 74 | `0x23d0` | `CGenericMessage` | `GetType` | Partial | Header field access exists via MessageHeader; no CGenericMessage class. |
| 75 | `0x3770` | `RecvBuffer` | `InitBuffer` | Partial | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 76 | `0x3870` | `SendBuffer` | `InitBuffer` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 77 | `0x1c70` | `CClientTCPSocket` | `InitClientState` | Partial | Mapped to ClientTcpConnection/TcpSocket lifecycle; original Winsock async interface absent. |
| 78 | `0x1c90` | `CClientTCPSocket` | `InitClientTCP` | Partial | Mapped to ClientTcpConnection/TcpSocket lifecycle; original Winsock async interface absent. |
| 79 | `0x2830` | `CServerTCPSocket` | `InitServerTCP` | Missing | No SPSocket listener/Winsock event integration; server still uses Boost.Asio accept loop. |
| 80 | `0x24a0` | `CGenericSocket` | `InitSocket` | Partial | Mapped to SPSocket TcpSocket; no original socket-error API. |
| 81 | `0x11e0` | `CClientObject` | `InitState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 82 | `0x36e0` | `CUDPSocket` | `InitState` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 83 | `0x30e0` | `CUDPSocket` | `InitUDP` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 84 | `0x3800` | `RecvBuffer` | `IsAllRecvMsg` | Partial | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 85 | `0x1420` | `SendBuffer` | `IsBlocked` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 86 | `0x1540` | `CClientTCPSocket` | `IsConnect` | Partial | Mapped to ClientTcpConnection/TcpSocket lifecycle; original Winsock async interface absent. |
| 87 | `0x1960` | `CClientObject` | `IsExist` | Missing | CClientObject lifecycle and state container are not recovered. |
| 88 | `0x1170` | `CClientObject` | `IsValid` | Missing | CClientObject lifecycle and state container are not recovered. |
| 89 | `0x2420` | `CGenericMessage` | `MakeDigest` | Recovered | Implemented in SPSocket Codec/MessageHeader and covered by tests. |
| 90 | `0x1190` | `CClientObject` | `New` | Missing | CClientObject lifecycle and state container are not recovered. |
| 91 | `0x1fa0` | `CClientTCPSocket` | `ReceiveLoop` | Partial | Nonblocking ClientTcpConnection tick loop replaces the Winsock message loop; not API-identical. |
| 92 | `0x2e30` | `CServerTCPSocket` | `ReceiveLoop` | Partial | ServerConnection handles framing/queue; Asio owns async readiness and TcpMessageHandler owns dispatch. |
| 93 | `0x3340` | `CUDPSocket` | `ReceiveLoop` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 94 | `0x21a0` | `CClientTCPSocket` | `ReceiveProcess` | Partial | Nonblocking ClientTcpConnection tick loop replaces the Winsock message loop; not API-identical. |
| 95 | `0x2d40` | `CServerTCPSocket` | `ReceiveProcess` | Partial | ServerConnection handles framing/queue; Asio owns async readiness and TcpMessageHandler owns dispatch. |
| 96 | `0x1e90` | `CClientTCPSocket` | `SendLoop` | Partial | Nonblocking ClientTcpConnection tick loop replaces the Winsock message loop; not API-identical. |
| 97 | `0x2b60` | `CServerTCPSocket` | `SendLoop` | Partial | ServerConnection handles framing/queue; Asio owns async readiness and TcpMessageHandler owns dispatch. |
| 98 | `0x3240` | `CUDPSocket` | `SendLoop` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 99 | `0x2400` | `CGenericMessage` | `SetBasicHeader` | Recovered | Implemented in SPSocket Codec/MessageHeader and covered by tests. |
| 100 | `0x1400` | `SendBuffer` | `SetBlock` | Partial | Queue behavior is inside ClientTcpConnection/ServerConnection; no SendBuffer class. |
| 101 | `0x2320` | `CClientTCPSocket` | `SetRcvClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 102 | `0x12e0` | `CClientObject` | `SetRcvServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 103 | `0x3730` | `CUDPSocket` | `SetRcvState` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 104 | `0x2300` | `CClientTCPSocket` | `SetSndClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 105 | `0x12c0` | `CClientObject` | `SetSndServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 106 | `0x3700` | `CUDPSocket` | `SetSndStateIfFirst` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 107 | `0x23f0` | `CGenericMessage` | `SetState` | Partial | Header field access exists via MessageHeader; no CGenericMessage class. |
| 108 | `0x35e0` | `CUDPSocket` | `SocketErrorMsg` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
| 109 | `0x1360` | `CClientObject` | `UpdateMsgCount` | Missing | CClientObject lifecycle and state container are not recovered. |
| 110 | `0x2370` | `CClientTCPSocket` | `UpdateRcvClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 111 | `0x1340` | `CClientObject` | `UpdateRcvServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 112 | `0x3790` | `RecvBuffer` | `UpdateRecvData` | Partial | Stream parsing is inside ClientTcpConnection/ServerConnection; no RecvBuffer class. |
| 113 | `0x2360` | `CClientTCPSocket` | `UpdateSndClientState` | Partial | Internal rx/tx state exists in ClientTcpConnection; accessors are not public API. |
| 114 | `0x1320` | `CClientObject` | `UpdateSndServerState` | Missing | CClientObject lifecycle and state container are not recovered. |
| 115 | `0x3760` | `CUDPSocket` | `UpdateSndState` | Missing | UDP codec functions are reused by new-sp-server, but CUDPSocket socket class is not recovered. |
