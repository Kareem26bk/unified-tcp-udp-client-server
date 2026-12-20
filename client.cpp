// Unified C++11 TCP/UDP and Stop-and-Wait ACK client (Winsock2).
#include <cstring>
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

constexpr int PORT = 9000;
constexpr int BUFFER_SIZE = 1024;
constexpr int MAX_ACK_ATTEMPTS = 3;
constexpr size_t ACK_PREFIX_LEN = 4; // "ACK:"
constexpr const char* TARGET_IP = "127.0.0.1";
constexpr DWORD UDP_TIMEOUT_MS = 2000;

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

void runTcpClient(const std::string& msg) {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "[ERROR] socket() failed: " << WSAGetLastError() << "\n";
        return;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, TARGET_IP, &serverAddr.sin_addr);

    if (connect(sock, reinterpret_cast<const sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "[ERROR] connect() failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        return;
    }
    std::cout << "[TCP CLIENT] Connected to " << TARGET_IP << ":" << PORT << "\n";

    if (sendAll(sock, msg + "\n")) {
        std::cout << "Client sent:     " << msg << "\n";
        std::string reply;
        if (recvLine(sock, reply)) {
            std::cout << "Client received: " << reply << "\n";
        }
    }

    shutdown(sock, SD_SEND);
    closesocket(sock);
    std::cout << "[TCP CLIENT] Connection terminated by client.\n";
}

void runUdpClient(const std::string& msg, bool ackMode = false) {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "[ERROR] socket() failed: " << WSAGetLastError() << "\n";
        return;
    }

    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&UDP_TIMEOUT_MS), sizeof(UDP_TIMEOUT_MS));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, TARGET_IP, &serverAddr.sin_addr);

    // Keep the same message ID across retries so the server/client can correlate ACKs.
    std::string request = ackMode ? "ID:" + std::to_string(GetTickCount64()) + ":" + msg : msg;
    if (ackMode && request.size() + ACK_PREFIX_LEN >= BUFFER_SIZE) {
        std::cerr << "[ERROR] ACK demo message too long.\n";
        closesocket(sock);
        return;
    }

    int maxAttempts = ackMode ? MAX_ACK_ATTEMPTS : 1;
    for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
        int sent = sendto(sock, request.c_str(), static_cast<int>(request.length()), 0,
                          reinterpret_cast<const sockaddr*>(&serverAddr), sizeof(serverAddr));
        if (sent == SOCKET_ERROR) {
            std::cerr << "[ERROR] sendto() failed: " << WSAGetLastError() << "\n";
            closesocket(sock);
            return;
        }
        std::cout << "[UDP CLIENT] Sent: " << request << "\n";

        char buffer[BUFFER_SIZE];
        sockaddr_in fromAddr{};
        int fromLen = sizeof(fromAddr);

        int bytes = recvfrom(sock, buffer, BUFFER_SIZE - 1, 0,
                             reinterpret_cast<sockaddr*>(&fromAddr), &fromLen);

        if (bytes == SOCKET_ERROR) {
            int error = WSAGetLastError();
            if (ackMode && error == WSAETIMEDOUT && attempt < maxAttempts) {
                std::cout << "[ACK] Timeout, retrying (attempt " << attempt + 1 << ")...\n";
                continue;
            }
            std::cerr << "[ERROR] recvfrom() timed out or failed (Code: " << error << ")\n";
        } else {
            buffer[bytes] = '\0';
            std::string reply(buffer, bytes);
            bool validAck = !ackMode ||
                            (reply == "ACK:" + request &&
                             fromAddr.sin_addr.s_addr == serverAddr.sin_addr.s_addr &&
                             fromAddr.sin_port == serverAddr.sin_port);

            if (!validAck) {
                std::cerr << "[ACK] Wrong ACK or sender.\n";
                if (attempt < maxAttempts) {
                    continue;
                }
            } else {
                std::cout << "Client received: " << reply << "\n";
                if (ackMode) {
                    std::cout << "[ACK] Confirmed on attempt " << attempt << "!\n";
                }
            }
        }
        break;
    }

    closesocket(sock);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: .\\client.exe <tcp|udp|udp-ack> [optional_message]\n";
        return 1;
    }

    std::string mode = argv[1];
    std::string message = (argc > 2) ? argv[2] : "Hello";

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[ERROR] WSAStartup failed.\n";
        return 1;
    }

    if (mode == "tcp" || mode == "--tcp") {
        runTcpClient(message);
    } else if (mode == "udp" || mode == "--udp" ||
               mode == "udp-ack" || mode == "--udp-ack") {
        runUdpClient(message, mode == "udp-ack" || mode == "--udp-ack");
    } else {
        std::cout << "[ERROR] Unknown mode.\n";
    }

    WSACleanup();
    return 0;
}
