#include "SPSocket/SocketError.hpp"

#include <cerrno>

#ifdef _WIN32
#include <mutex>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#else
#include <atomic>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#endif

namespace sps {
namespace {

// Counts explicit runtime references, not the initialization done by socket open().
#ifdef _WIN32
std::mutex runtime_mutex;
int runtime_refs = 0;
#else
std::atomic<int> runtime_refs{0};

int map_errno(int error) noexcept {
    switch (error) {
        case EINTR: return kWsaEintr;
        case EACCES:
        case EPERM: return kWsaEacces;
        case EFAULT: return kWsaEfault;
        case EINVAL: return kWsaEinval;
        case EMFILE:
        case ENFILE: return kWsaEmfile;
        case EAGAIN:
#if EWOULDBLOCK != EAGAIN
        case EWOULDBLOCK:
#endif
            return kWsaEwouldblock;
        case EINPROGRESS: return kWsaEinprogress;
        case EALREADY: return kWsaEalready;
        case ENOTSOCK: return kWsaEnotsock;
        case EDESTADDRREQ: return kWsaEdestaddrreq;
        case EMSGSIZE: return kWsaEmsgsize;
        case EPROTOTYPE: return kWsaEprototype;
        case ENOPROTOOPT: return kWsaEnoprotoopt;
        case EPROTONOSUPPORT: return kWsaEprotonosupport;
        case EOPNOTSUPP: return kWsaEopnotsupp;
        case EAFNOSUPPORT: return kWsaEafnosupport;
        case EADDRINUSE: return kWsaEaddrinuse;
        case EADDRNOTAVAIL: return kWsaEaddrnotavail;
        case ENETDOWN: return kWsaEnetdown;
        case ENETUNREACH: return kWsaEnetunreach;
        case ENETRESET: return kWsaEnetreset;
        case ECONNABORTED: return kWsaEconnaborted;
        case ECONNRESET: return kWsaEconnreset;
        case ENOBUFS:
        case ENOMEM: return kWsaEnobufs;
        case EISCONN: return kWsaEisconn;
        case ENOTCONN: return kWsaEnotconn;
        case ESHUTDOWN: return kWsaEshutdown;
        case ETIMEDOUT: return kWsaEtimedout;
        case ECONNREFUSED: return kWsaEconnrefused;
        case ELOOP: return kWsaEloop;
        case ENAMETOOLONG: return kWsaEnametoolong;
        case EHOSTDOWN: return kWsaEhostdown;
        case EHOSTUNREACH: return kWsaEhostunreach;
        default: return error;
    }
}
#endif

}  // namespace

bool initialize_socket_runtime() noexcept {
#ifdef _WIN32
    const std::lock_guard lock(runtime_mutex);
    if (runtime_refs == 0) {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    }
    ++runtime_refs;
    return true;
#else
    runtime_refs.fetch_add(1);
    return true;
#endif
}

void shutdown_socket_runtime() noexcept {
#ifdef _WIN32
    const std::lock_guard lock(runtime_mutex);
    if (runtime_refs > 0 && --runtime_refs == 0) WSACleanup();
#else
    const int previous = runtime_refs.fetch_sub(1);
    if (previous <= 0) runtime_refs.store(0);
#endif
}

int last_socket_error() noexcept {
#ifdef _WIN32
    return WSAGetLastError();
#else
    return map_errno(errno);
#endif
}

std::string_view socket_error_name(int code) noexcept {
    switch (code) {
        case kWsaEintr: return "WSAEINTR";
        case kWsaEacces: return "WSAEACCES";
        case kWsaEfault: return "WSAEFAULT";
        case kWsaEinval: return "WSAEINVAL";
        case kWsaEmfile: return "WSAEMFILE";
        case kWsaEwouldblock: return "WSAEWOULDBLOCK";
        case kWsaEinprogress: return "WSAEINPROGRESS";
        case kWsaEalready: return "WSAEALREADY";
        case kWsaEnotsock: return "WSAENOTSOCK";
        case kWsaEdestaddrreq: return "WSAEDESTADDRREQ";
        case kWsaEmsgsize: return "WSAEMSGSIZE";
        case kWsaEprototype: return "WSAEPROTOTYPE";
        case kWsaEnoprotoopt: return "WSAENOPROTOOPT";
        case kWsaEprotonosupport: return "WSAEPROTONOSUPPORT";
        case kWsaEsocktnosupport: return "WSAESOCKTNOSUPPORT";
        case kWsaEopnotsupp: return "WSAEOPNOTSUPP";
        case kWsaEpfnosupport: return "WSAEPFNOSUPPORT";
        case kWsaEafnosupport: return "WSAEAFNOSUPPORT";
        case kWsaEaddrinuse: return "WSAEADDRINUSE";
        case kWsaEaddrnotavail: return "WSAEADDRNOTAVAIL";
        case kWsaEnetdown: return "WSAENETDOWN";
        case kWsaEnetunreach: return "WSAENETUNREACH";
        case kWsaEnetreset: return "WSAENETRESET";
        case kWsaEconnaborted: return "WSAECONNABORTED";
        case kWsaEconnreset: return "WSAECONNRESET";
        case kWsaEnobufs: return "WSAENOBUFS";
        case kWsaEisconn: return "WSAEISCONN";
        case kWsaEnotconn: return "WSAENOTCONN";
        case kWsaEshutdown: return "WSAESHUTDOWN";
        case kWsaEtimedout: return "WSAETIMEDOUT";
        case kWsaEconnrefused: return "WSAECONNREFUSED";
        case kWsaEloop: return "WSAELOOP";
        case kWsaEnametoolong: return "WSAENAMETOOLONG";
        case kWsaEhostdown: return "WSAEHOSTDOWN";
        case kWsaEhostunreach: return "WSAEHOSTUNREACH";
        case kWsaSysnotready: return "WSASYSNOTREADY";
        case kWsaVernotsupported: return "WSAVERNOTSUPPORTED";
        case kWsaNotinitialised: return "WSANOTINITIALISED";
        case kWsaEdiscon: return "WSAEDISCON";
        case kWsaHostNotFound: return "WSAHOST_NOT_FOUND";
        case kWsaTryAgain: return "WSATRY_AGAIN";
        case kWsaNoRecovery: return "WSANO_RECOVERY";
        case kWsaNoData: return "WSANO_DATA";
        default: return "UNKNOWN";
    }
}

std::string socket_error_text(int code) {
    const auto name = socket_error_name(code);
    if (name != "UNKNOWN") return std::string("CheckSocketError:") + std::string(name);
    return "CheckSocketError: Exception (" + std::to_string(code) + ")";
}

}  // namespace sps
