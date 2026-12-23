# Evidence and Recovery Notes

This repository is a clean-room implementation. The original Windows binary is
only an oracle and is never linked or shipped.

Confirmed reference points used by this implementation:

- `IOSocketDLL.dll` is an IO Entertainment transport/message library, not a
  protocol definition. It contains socket, buffer, message-header, MD5/checksum,
  byte-transform, and state-validation behavior.
- Server DLL: `old_spgame_client/Server/iosocketdll.dll` (readable PE32); client
  DLL: `old_spgame_client/SPGENS/iosocketdll.dll` (protected).
- Header: 20 bytes, little-endian fields `size`, `type`, `thirdField` (`11036`),
  `checksum`, `state`; checksum offset 12, state offset 16.
- `MakeDigest` is MD5 with the checksum field zeroed, followed by XOR of the
  four little-endian MD5 words.
- Windows-client transform: sender applies `~rotl3` to bytes after the first
  four; receiver applies `~rotr3` before header/checksum validation.
- Legacy transform: sender uses `^ 0x74` and `~rotl3`; server-side receive uses
  `^ 0x3c` and `~rotr3` before validation.
- State progression is `mixed = (~state + 0x14fb) * 31; mixed ^ (mixed >> 16)`
  with 32-bit wrap; unseeded state `-1` is preserved.
- DLL frame size range is `0x14..0x4014`; recovered server/client evidence and
  captures pin the per-connection state and transform behavior.

Open work: complete the export inventory (all server/client exports, including
the protected client-only entries) and recover remaining socket/buffer class
behavior before claiming complete DLL parity.
