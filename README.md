# Unified C++11 TCP/UDP & Stop-and-Wait ACK Client/Server

A Windows Winsock2 (`Ws2_32.dll`) implementation in C++11 combining connection-oriented TCP (`SOCK_STREAM`), connectionless UDP (`SOCK_DGRAM`), and an application-layer Stop-and-Wait acknowledgment mechanism over UDP on `127.0.0.1:9000`.

## Features

- **TCP Mode (`tcp`):** Stream framing helpers (`sendAll`, `recvLine`) using `\n` and client-initiated termination via `shutdown(sock, SD_SEND)`.
- **UDP Mode (`udp`):** Direct datagram exchange (`sendto` / `recvfrom`) with `SO_RCVTIMEO` receive timeout protection.
- **UDP Stop-and-Wait ACK (`udp-ack` / `udp-ack-drop`):** Unique message IDs (`GetTickCount64()`), retries (`WSAETIMEDOUT`), first-ACK drop simulation, and 3-way reply verification.

## Build (MinGW / Windows)

```powershell
g++ -std=c++11 -D_WIN32_WINNT=0x0600 -Wall -Wextra server.cpp -o server.exe -lws2_32
g++ -std=c++11 -D_WIN32_WINNT=0x0600 -Wall -Wextra client.cpp -o client.exe -lws2_32
