// Unified C++11 TCP/UDP and Stop-and-Wait ACK server (Winsock2).
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

constexpr int PORT = 9000;
constexpr int BUFFER_SIZE = 1024;
constexpr const char* SERVER_IP = "127.0.0.1";

bool sendAll(SOCKET sock, const std::string& msg) {
    int totalSent = 0;
    int len = static_cast<int>(msg.length());
    while (totalSent < len) {
        int sent = send(sock, msg.c_str() + totalSent, len - totalSent, 0);
        if (sent == SOCKET_ERROR) {
            std::cerr << "[ERROR] send() failed: " << WSAGetLastError() << "\n";
            return false;
        }
        totalSent += sent;
    }
    return true;
}

bool recvLine(SOCKET sock, std::string& outMsg) {
    outMsg.clear();
    char ch;
    while (true) {
        int bytes = recv(sock, &ch, 1, 0);
        if (bytes == SOCKET_ERROR) {
            std::cerr << "[ERROR] recv() failed: " << WSAGetLastError() << "\n";
            return false;
        }
        if (bytes == 0) {
            return false;
        }
        if (ch == '\n') {
            return true;
        }
        outMsg.push_back(ch);
    }
}

void runTcpServer() {
    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET) {
        std::cerr << "[ERROR] socket() failed: " << WSAGetLastError() << "\n";
        return;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &serverAddr.sin_addr);

    if (bind(listenSock, reinterpret_cast<const sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "[ERROR] bind() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        return;
    }

    if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "[ERROR] listen() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        return;
    }

    std::cout << "[TCP SERVER] Listening on " << SERVER_IP << ":" << PORT << "\n";

    while (true) {
        sockaddr_in clientAddr{};
        int clientLen = sizeof(clientAddr);

        SOCKET clientSock = accept(listenSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientSock == INVALID_SOCKET) {
            std::cerr << "[ERROR] accept() failed: " << WSAGetLastError() << "\n";
            continue;
        }

        char clientIp[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIp, sizeof(clientIp));
        uint16_t clientPort = ntohs(clientAddr.sin_port);
        std::cout << "[TCP SERVER] Client connected from " << clientIp << ":" << clientPort << "\n";

        std::string receivedMsg;
        if (recvLine(clientSock, receivedMsg)) {
            std::cout << "Server received: " << receivedMsg << "\n";
            std::string reply = "Hi from Server";
            if (sendAll(clientSock, reply + "\n")) {
                std::cout << "Server replied:  " << reply << "\n";
            }
        }

        std::string dummy;
        if (!recvLine(clientSock, dummy)) {
            std::cout << "[TCP SERVER] Client terminated the connection.\n";
        }

        closesocket(clientSock);
    }

    closesocket(listenSock);
}

void runUdpServer(bool ackMode = false, bool dropFirstAck = false) {
    SOCKET udpSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (udpSock == INVALID_SOCKET) {
        std::cerr << "[ERROR] socket() failed: " << WSAGetLastError() << "\n";
        return;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &serverAddr.sin_addr);

    if (bind(udpSock, reinterpret_cast<const sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "[ERROR] bind() failed: " << WSAGetLastError() << "\n";
        closesocket(udpSock);
        return;
    }

    std::cout << "[UDP SERVER] Listening on " << SERVER_IP << ":" << PORT << "\n";

    char buffer[BUFFER_SIZE];
    sockaddr_in clientAddr{};
    int clientLen = sizeof(clientAddr);

    while (true) {
        clientLen = sizeof(clientAddr);
        int bytes = recvfrom(udpSock, buffer, BUFFER_SIZE - 1, 0,
                             reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (bytes == SOCKET_ERROR) {
            std::cerr << "[ERROR] recvfrom() failed: " << WSAGetLastError() << "\n";
            continue;
        }

        buffer[bytes] = '\0';

        char clientIp[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIp, sizeof(clientIp));
        uint16_t clientPort = ntohs(clientAddr.sin_port);
        std::cout << "[UDP SERVER] Datagram from " << clientIp << ":" << clientPort
                  << " -> " << buffer << "\n";

        std::string reply = ackMode ? "ACK:" + std::string(buffer, bytes) : "Hi from Server";
        if (dropFirstAck) {
            std::cout << "[TEST] Intentionally skipping first ACK.\n";
            dropFirstAck = false;
            continue;
        }

        int sent = sendto(udpSock, reply.c_str(), static_cast<int>(reply.length()), 0,
                          reinterpret_cast<const sockaddr*>(&clientAddr), clientLen);
        if (sent == SOCKET_ERROR) {
            std::cerr << "[ERROR] sendto() failed: " << WSAGetLastError() << "\n";
        } else {
            std::cout << "Server replied:  " << reply << "\n";
        }
    }

    closesocket(udpSock);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: .\\server.exe <tcp|udp|udp-ack|udp-ack-drop>\n";
        return 1;
    }

    std::string mode = argv[1];

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[ERROR] WSAStartup failed.\n";
        return 1;
    }

    if (mode == "tcp" || mode == "--tcp") {
        runTcpServer();
    } else if (mode == "udp" || mode == "--udp" ||
               mode == "udp-ack" || mode == "--udp-ack" ||
               mode == "udp-ack-drop") {
        runUdpServer(mode != "udp" && mode != "--udp", mode == "udp-ack-drop");
    } else {
        std::cout << "[ERROR] Unknown mode.\n";
    }

    WSACleanup();
    return 0;
}
