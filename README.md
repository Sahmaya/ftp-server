# FTP Server
 
A standards-compliant FTP server implemented in C++ from RFC 959 and RFC 2428 specifications, supporting IPv6 and cross-platform deployment on Windows and Unix.
 
## Overview
 
Built as part of my Operating Systems and Networks course. The server handles real FTP protocol commands over IPv6 in active mode, tested against a real Windows FTP client.
 
## Features
 
- USER and PASS authentication
- TYPE command supporting ASCII and binary transfer modes
- EPRT command for IPv6 active mode data connections (RFC 2428)
- LIST command sending directory listings over the data connection
- RETR command for binary file transfer
- QUIT for clean client disconnection
- Graceful 502 responses for unsupported commands
- Full IPv6 upgrade from IPv4-only codebase
- Cross-platform build targeting Windows and Unix
## Tech Stack
 
- Language: C++
- Networking: Raw BSD sockets, IPv6
- Standards: RFC 959 (FTP), RFC 2428 (EPSV/EPRT)
- Build: Makefile, cross-platform preprocessor conditionals
## Architecture
 
FTP uses two separate TCP connections simultaneously:
 
- Control connection: persistent connection on port 9000 carrying all commands and responses as plain text
- Data connection: opened only when transferring data, closed immediately after
This dual-connection architecture is the core complexity of FTP. The server manages both connections concurrently, synchronising their lifecycle correctly.
 
## IPv6 Implementation
 
The starter code was IPv4-only. The upgrade involved replacing all IPv4-specific socket constructs:
 
| IPv4 | IPv6 Replacement |
|------|-----------------|
| sockaddr_in | sockaddr_storage |
| AF_INET | AF_INET6 |
| INADDR_ANY | in6addr_any |
| inet_ntoa() | getnameinfo() |
| inet_addr() | inet_pton() |
 
## How to Run
 
### Unix / Mac
 
```bash
make
./server.out 9000
```
 
### Windows
 
```bash
g++ -o server.exe server.cpp -lws2_32
server.exe 9000
```
 
### Connecting with an FTP client
 
```bash
ftp localhost 9000
```
 
Credentials: napoleon / 342
 
## Key Concepts Demonstrated
 
- Raw socket programming without any library abstraction
- Network protocol implementation from RFC specification
- IPv6 dual-stack compatibility
- Cross-platform C++ with preprocessor conditionals
- Concurrent TCP connection management
- Binary file transfer over network sockets
