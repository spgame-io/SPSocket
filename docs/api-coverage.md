# API Coverage

Status is intentionally conservative. "Recovered" below means the behavior is
covered by clean-room code and tests in this repository; it does not claim
binary or ABI compatibility with the original Windows DLL.

| Area | Status |
| --- | --- |
| 20-byte header encode/decode and constants | Implemented and tested |
| MD5 `MakeDigest` / checksum XOR | Implemented and tested |
| Legacy and Windows-client byte transforms | Implemented and tested |
| State progression and DLL frame bounds (`0x14..0x4014`) | Implemented and tested |
| Server incremental frame parsing and transform detection | Implemented and tested |
| Server outbound state assignment, encryption, queueing | Implemented and tested |
| Client TCP connection state, queues, transforms, native POSIX socket | Implemented; covered by `spgame` tests |
| Win32 native socket backend | Implemented source; not yet exercised on Windows here |
| UDP codec/transform behavior | Used by `new-sp-server` through SPSocket codec |
| Native UDP socket/listener classes | Pending |
| Full export inventory of server/client DLLs | Pending |
| Client-only exports and protected client DLL internals | Pending |
| Original buffer/Winsock async-loop API parity | Pending |

The original DLLs, raw captures, and decompiler output must not be committed.
See `docs/evidence.md` for the reference points already recovered.
