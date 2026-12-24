#pragma once

#include <string>
#include <string_view>

namespace sps {

/// Winsock-style error numbers. `last_socket_error()` maps recognized POSIX
/// errors to this numbering; unrecognized values pass through unchanged.
inline constexpr int kWsaEintr = 10004;
inline constexpr int kWsaEacces = 10013;
inline constexpr int kWsaEfault = 10014;
inline constexpr int kWsaEinval = 10022;
inline constexpr int kWsaEmfile = 10024;
inline constexpr int kWsaEwouldblock = 10035;
inline constexpr int kWsaEinprogress = 10036;
inline constexpr int kWsaEalready = 10037;
inline constexpr int kWsaEnotsock = 10038;
inline constexpr int kWsaEdestaddrreq = 10039;
inline constexpr int kWsaEmsgsize = 10040;
inline constexpr int kWsaEprototype = 10041;
inline constexpr int kWsaEnoprotoopt = 10042;
inline constexpr int kWsaEprotonosupport = 10043;
inline constexpr int kWsaEsocktnosupport = 10044;
inline constexpr int kWsaEopnotsupp = 10045;
inline constexpr int kWsaEpfnosupport = 10046;
inline constexpr int kWsaEafnosupport = 10047;
inline constexpr int kWsaEaddrinuse = 10048;
inline constexpr int kWsaEaddrnotavail = 10049;
inline constexpr int kWsaEnetdown = 10050;
inline constexpr int kWsaEnetunreach = 10051;
inline constexpr int kWsaEnetreset = 10052;
inline constexpr int kWsaEconnaborted = 10053;
inline constexpr int kWsaEconnreset = 10054;
inline constexpr int kWsaEnobufs = 10055;
inline constexpr int kWsaEisconn = 10056;
inline constexpr int kWsaEnotconn = 10057;
inline constexpr int kWsaEshutdown = 10058;
inline constexpr int kWsaEtimedout = 10060;
inline constexpr int kWsaEconnrefused = 10061;
inline constexpr int kWsaEloop = 10062;
inline constexpr int kWsaEnametoolong = 10063;
inline constexpr int kWsaEhostdown = 10064;
inline constexpr int kWsaEhostunreach = 10065;
inline constexpr int kWsaSysnotready = 10091;
inline constexpr int kWsaVernotsupported = 10092;
inline constexpr int kWsaNotinitialised = 10093;
inline constexpr int kWsaEdiscon = 10101;
inline constexpr int kWsaHostNotFound = 11001;
inline constexpr int kWsaTryAgain = 11002;
inline constexpr int kWsaNoRecovery = 11003;
inline constexpr int kWsaNoData = 11004;

/// Acquires one explicit process runtime reference. Returns false if startup
/// fails. Windows socket `open()` methods do not require this explicit call.
bool initialize_socket_runtime() noexcept;
/// Releases a reference acquired by a successful `initialize_socket_runtime()`.
void shutdown_socket_runtime() noexcept;

/// Reads the current thread's OS error value (mapped where known on POSIX).
/// Read it promptly after a native failure; library validation failures do
/// not necessarily set it. It is not a per-socket error record.
[[nodiscard]] int last_socket_error() noexcept;

/// Returns a static symbolic name such as `WSAEWOULDBLOCK`, or `UNKNOWN`.
[[nodiscard]] std::string_view socket_error_name(int code) noexcept;

/// Formats diagnostic text with the symbolic name or, if unknown, the number.
[[nodiscard]] std::string socket_error_text(int code);

}  // namespace sps
