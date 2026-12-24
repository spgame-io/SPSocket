#include <SPSocket/TcpSocket.hpp>

int main() {
    sps::TcpListener listener;
    return listener.open("127.0.0.1", 0) && listener.local_port() != 0 ? 0 : 1;
}
