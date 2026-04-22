//=======================================================================================================================
// Cross-platform, Active mode FTP SERVER
// Course: 159.342
// Student ID: 24012404
//=======================================================================================================================

#if defined __unix__ || defined __APPLE__
  #include <unistd.h>
  #include <errno.h>
  #include <stdlib.h>
  #include <stdio.h>
  #include <string.h>
  #include <sys/types.h>
  #include <sys/socket.h>
  #include <arpa/inet.h>
  #include <netdb.h>
  #include <iostream>
#elif defined _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <stdlib.h>
  #include <stdio.h>
  #include <iostream>
  #define WSVERS MAKEWORD(2,2)
  WSADATA wsadata;
#endif

#define BUFFER_SIZE 512

// tracks whether client wants binary or ascii transfer
enum class FileType { BINARY, TEXT, UNKNOWN };

int main(int argc, char *argv[]) {

    FileType file_type = FileType::UNKNOWN;
    bool logged_in = false;  // must be true before LIST or RETR will work

#if defined _WIN32
    int err = WSAStartup(WSVERS, &wsadata);
    if (err != 0) {
        WSACleanup();
        printf("WSAStartup failed\n");
        exit(1);
    }
#endif

    //********************************************************************
    // SETUP - using getaddrinfo instead of sockaddr_in for IPv6 compliance
    //********************************************************************
    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET6;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags    = AI_PASSIVE;

    const char* port_str = (argc == 2) ? argv[1] : "9000";

    if (getaddrinfo(NULL, port_str, &hints, &res) != 0) {
        printf("getaddrinfo failed\n");
        exit(1);
    }

#if defined __unix__ || defined __APPLE__
    int s, ns;
    int s_data_act;
    int ns_data = -1;
#elif defined _WIN32
    SOCKET s, ns;
    SOCKET s_data_act;
    SOCKET ns_data = INVALID_SOCKET;
#endif

    char send_buffer[BUFFER_SIZE];
    char receive_buffer[BUFFER_SIZE];

    printf("\n============================================\n");
    printf("   << 159.342 Cross-platform FTP Server >>");
    printf("\n============================================\n");
    printf("   submitted by: 24012404");
    printf("\n           date: April 2026");
    printf("\n============================================\n");

    //********************************************************************
    // SOCKET
    //********************************************************************
    s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);

#if defined __unix__ || defined __APPLE__
    if (s < 0) { printf("socket failed\n"); exit(1); }
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    int ipv6only = 0; // accept both ipv4 and ipv6
    setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &ipv6only, sizeof(ipv6only));
#elif defined _WIN32
    if (s == INVALID_SOCKET) { printf("socket failed\n"); exit(1); }
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
#endif

    //********************************************************************
    // BIND
    //********************************************************************
    if (bind(s, res->ai_addr, (int)res->ai_addrlen) != 0) {
        printf("Bind failed!\n");
        exit(0);
    }
    freeaddrinfo(res);

    //********************************************************************
    // LISTEN
    //********************************************************************
    listen(s, 5);

    // store data connection details from EPRT command
    char eprt_ip[NI_MAXHOST];
    char eprt_port[NI_MAXSERV];
    int active = 0;

    int count = 0;

    //********************************************************************
    // INFINITE LOOP
    //********************************************************************
    while (1) {

        struct sockaddr_storage remoteaddr; // replaced sockaddr_in - ipv6 compatible
        socklen_t addrlen = sizeof(remoteaddr);

        printf("\n------------------------------------------------------------------------\n");
        printf("SERVER is waiting for an incoming connection request at port:%s", port_str);
        printf("\n------------------------------------------------------------------------\n");

        //********************************************************************
        // ACCEPT
        //********************************************************************
        ns = accept(s, (struct sockaddr*)&remoteaddr, &addrlen);

#if defined __unix__ || defined __APPLE__
        if (ns < 0) break;
#elif defined _WIN32
        if (ns == INVALID_SOCKET) break;
#endif

        // getnameinfo replaces inet_ntoa - works with ipv6
        char client_ip[NI_MAXHOST], client_port_str[NI_MAXSERV];
        getnameinfo((struct sockaddr*)&remoteaddr, addrlen,
                    client_ip, sizeof(client_ip),
                    client_port_str, sizeof(client_port_str),
                    NI_NUMERICHOST | NI_NUMERICSERV);

        printf("\n============================================================================\n");
        printf("connected to [CLIENT IP %s, port %s]", client_ip, client_port_str);
        printf("\n============================================================================\n");

        // reset state for each new client
        logged_in = false;
        file_type = FileType::UNKNOWN;
        active = 0;
        memset(eprt_ip, 0, sizeof(eprt_ip));
        memset(eprt_port, 0, sizeof(eprt_port));

        // send welcome message
        count = snprintf(send_buffer, BUFFER_SIZE, "220 FTP Server ready.\r\n");
        if (count >= 0 && count < BUFFER_SIZE)
            send(ns, send_buffer, strlen(send_buffer), 0);

        //********************************************************************
        // COMMUNICATION LOOP per CLIENT
        //********************************************************************
        while (1) {

            int n = 0;
            int bytes;

            // receive byte by byte until newline
            while (1) {
                bytes = recv(ns, &receive_buffer[n], 1, 0);
                if (bytes <= 0) break;
                if (receive_buffer[n] == '\n') { receive_buffer[n] = '\0'; break; }
                if (receive_buffer[n] != '\r') n++; // trim CRs
            }

            if (bytes == 0) printf("\nclient has gracefully exited.\n");
            if (bytes <= 0) break;

            printf("[DEBUG INFO] command received: '%s\\r\\n' \n", receive_buffer);

            //---
            if (strncmp(receive_buffer, "USER", 4) == 0) {
                printf("Logging in...\n");
                count = snprintf(send_buffer, BUFFER_SIZE, "331 Password required.\r\n");
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            else if (strncmp(receive_buffer, "PASS", 4) == 0) {
                char* pass_attempt = receive_buffer + 5;
                int plen = strlen(pass_attempt);
                while (plen > 0 && (pass_attempt[plen-1] == ' ' || pass_attempt[plen-1] == '\r'))
                    pass_attempt[--plen] = '\0';

                if (strcmp(pass_attempt, "342") == 0) {
                    logged_in = true;
                    count = snprintf(send_buffer, BUFFER_SIZE, "230 User logged in okay.\r\n");
                } else {
                    logged_in = false;
                    count = snprintf(send_buffer, BUFFER_SIZE, "530 Login incorrect.\r\n");
                }
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            else if (strncmp(receive_buffer, "SYST", 4) == 0) {
                printf("Information about the system\n");
                count = snprintf(send_buffer, BUFFER_SIZE, "215 Windows 64-bit\r\n");
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            else if (strncmp(receive_buffer, "TYPE", 4) == 0) {
                char type_char = (strlen(receive_buffer) > 5) ? receive_buffer[5] : '?';
                if (type_char == 'I') {
                    file_type = FileType::BINARY;
                    count = snprintf(send_buffer, BUFFER_SIZE, "200 Type set to I.\r\n");
                } else if (type_char == 'A') {
                    file_type = FileType::TEXT;
                    count = snprintf(send_buffer, BUFFER_SIZE, "200 Type set to A.\r\n");
                } else {
                    count = snprintf(send_buffer, BUFFER_SIZE, "504 Type not supported.\r\n");
                }
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            else if (strncmp(receive_buffer, "EPRT", 4) == 0) {
                // parse EPRT |2|ipv6address|port|
                char eprt_copy[BUFFER_SIZE];
                strncpy(eprt_copy, receive_buffer + 5, BUFFER_SIZE - 1);
                eprt_copy[BUFFER_SIZE - 1] = '\0';

                char* p1 = strchr(eprt_copy, '|');
                char* p2 = p1 ? strchr(p1 + 1, '|') : NULL;
                char* p3 = p2 ? strchr(p2 + 1, '|') : NULL;
                char* p4 = p3 ? strchr(p3 + 1, '|') : NULL;

                if (p2 && p3 && p4) {
                    int ip_len = (int)(p3 - p2 - 1);
                    strncpy(eprt_ip, p2 + 1, ip_len);
                    eprt_ip[ip_len] = '\0';

                    int port_len = (int)(p4 - p3 - 1);
                    strncpy(eprt_port, p3 + 1, port_len);
                    eprt_port[port_len] = '\0';

                    active = 1;
                    printf("===================================================\n");
                    printf("\tActive FTP mode, client is listening on [%s] port %s\n", eprt_ip, eprt_port);
                    printf("===================================================\n");
                    count = snprintf(send_buffer, BUFFER_SIZE, "200 EPRT command okay.\r\n");
                } else {
                    count = snprintf(send_buffer, BUFFER_SIZE, "501 Syntax error in EPRT.\r\n");
                }
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            // technically LIST is different to NLST but we make them the same here
            else if (strncmp(receive_buffer, "LIST", 4) == 0 ||
                     strncmp(receive_buffer, "NLST", 4) == 0) {

                if (!logged_in) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "530 Not logged in.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                if (!active) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Use EPRT first.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                struct addrinfo data_hints, *data_res;
                memset(&data_hints, 0, sizeof(data_hints));
                data_hints.ai_family   = AF_INET6;
                data_hints.ai_socktype = SOCK_STREAM;

                if (getaddrinfo(eprt_ip, eprt_port, &data_hints, &data_res) != 0) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Cannot open data connection.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                s_data_act = socket(data_res->ai_family, data_res->ai_socktype, data_res->ai_protocol);

                count = snprintf(send_buffer, BUFFER_SIZE, "150 Opening data connection.\r\n");
                if (count >= 0 && count < BUFFER_SIZE) {
                    send(ns, send_buffer, strlen(send_buffer), 0);
                    printf("[DEBUG INFO] <-- %s\n", send_buffer);
                }

                if (connect(s_data_act, data_res->ai_addr, (int)data_res->ai_addrlen) != 0) {
                    printf("data connection failed\n");
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Cannot open data connection.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    freeaddrinfo(data_res);
#if defined __unix__ || defined __APPLE__
                    close(s_data_act);
#elif defined _WIN32
                    closesocket(s_data_act);
#endif
                    active = 0;
                    continue;
                }
                freeaddrinfo(data_res);

#if defined __unix__ || defined __APPLE__
                system("ls -la > tmp.txt");
#elif defined _WIN32
                system("dir > tmp.txt");
#endif

                FILE* fin = fopen("tmp.txt", "r");
                char temp_buffer[80];
                printf("transferring directory listing...\n");
                while (!feof(fin)) {
                    strcpy(temp_buffer, "");
                    if (fgets(temp_buffer, 78, fin) != NULL) {
                        count = snprintf(send_buffer, BUFFER_SIZE, "%s", temp_buffer);
                        if (count >= 0 && count < BUFFER_SIZE)
                            send(s_data_act, send_buffer, strlen(send_buffer), 0);
                    }
                }
                fclose(fin);

#if defined __unix__ || defined __APPLE__
                close(s_data_act);
#elif defined _WIN32
                closesocket(s_data_act);
#endif
                active = 0;

                count = snprintf(send_buffer, BUFFER_SIZE, "226 Transfer complete.\r\n");
                if (count >= 0 && count < BUFFER_SIZE) {
                    send(ns, send_buffer, strlen(send_buffer), 0);
                    printf("[DEBUG INFO] <-- %s\n", send_buffer);
                }
            }

            //---
            else if (strncmp(receive_buffer, "RETR", 4) == 0) {

                if (!logged_in) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "530 Not logged in.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                if (!active) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Use EPRT first.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                // extract filename from "RETR blue.jpg"
                char filename[BUFFER_SIZE];
                if (strlen(receive_buffer) > 5) {
                    strncpy(filename, receive_buffer + 5, BUFFER_SIZE - 1);
                    filename[BUFFER_SIZE - 1] = '\0';
                    int flen = strlen(filename);
                    while (flen > 0 && (filename[flen-1] == ' ' || filename[flen-1] == '\r'))
                        filename[--flen] = '\0';
                } else {
                    count = snprintf(send_buffer, BUFFER_SIZE, "501 No filename given.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                printf("retrieving file: %s\n", filename);

                // open in binary mode for images, text mode for ascii
                const char* open_mode = (file_type == FileType::BINARY) ? "rb" : "r";
                FILE* file = fopen(filename, open_mode);

                if (!file) {
                    count = snprintf(send_buffer, BUFFER_SIZE, "550 File not found.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    active = 0;
                    continue;
                }

                struct addrinfo data_hints2, *data_res2;
                memset(&data_hints2, 0, sizeof(data_hints2));
                data_hints2.ai_family   = AF_INET6;
                data_hints2.ai_socktype = SOCK_STREAM;

                if (getaddrinfo(eprt_ip, eprt_port, &data_hints2, &data_res2) != 0) {
                    fclose(file);
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Cannot open data connection.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    continue;
                }

                s_data_act = socket(data_res2->ai_family, data_res2->ai_socktype, data_res2->ai_protocol);

                count = snprintf(send_buffer, BUFFER_SIZE, "150 Opening data connection for %s.\r\n", filename);
                if (count >= 0 && count < BUFFER_SIZE) {
                    send(ns, send_buffer, strlen(send_buffer), 0);
                    printf("[DEBUG INFO] <-- %s\n", send_buffer);
                }

                if (connect(s_data_act, data_res2->ai_addr, (int)data_res2->ai_addrlen) != 0) {
                    printf("data connection failed\n");
                    fclose(file);
                    count = snprintf(send_buffer, BUFFER_SIZE, "425 Cannot open data connection.\r\n");
                    if (count >= 0 && count < BUFFER_SIZE)
                        send(ns, send_buffer, strlen(send_buffer), 0);
                    freeaddrinfo(data_res2);
#if defined __unix__ || defined __APPLE__
                    close(s_data_act);
#elif defined _WIN32
                    closesocket(s_data_act);
#endif
                    active = 0;
                    continue;
                }
                freeaddrinfo(data_res2);

                // send file in chunks
                char file_buffer[4096];
                size_t bytes_read;
                long total_sent = 0;

                printf("transferring file %s...\n", filename);
                while ((bytes_read = fread(file_buffer, 1, sizeof(file_buffer), file)) > 0) {
                    size_t bytes_to_send = bytes_read;
                    size_t offset = 0;
                    while (bytes_to_send > 0) {
                        int sent = send(s_data_act, file_buffer + offset, (int)bytes_to_send, 0);
                        if (sent <= 0) break;
                        offset += sent;
                        bytes_to_send -= sent;
                    }
                    total_sent += bytes_read;
                }
                fclose(file);
                printf("sent %ld bytes\n", total_sent);

#if defined __unix__ || defined __APPLE__
                close(s_data_act);
#elif defined _WIN32
                closesocket(s_data_act);
#endif
                active = 0;

                count = snprintf(send_buffer, BUFFER_SIZE, "226 Transfer complete.\r\n");
                if (count >= 0 && count < BUFFER_SIZE) {
                    send(ns, send_buffer, strlen(send_buffer), 0);
                    printf("[DEBUG INFO] <-- %s\n", send_buffer);
                }
            }

            //---
            else if (strncmp(receive_buffer, "QUIT", 4) == 0) {
                printf("Quit\n");
                count = snprintf(send_buffer, BUFFER_SIZE, "221 Connection closed by client.\r\n");
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
                break;
            }

            //---
            else if (strncmp(receive_buffer, "OPTS", 4) == 0 ||
                     strncmp(receive_buffer, "FEAT", 4) == 0 ||
                     strncmp(receive_buffer, "PASV", 4) == 0 ||
                     strncmp(receive_buffer, "SIZE", 4) == 0 ||
                     strncmp(receive_buffer, "STOR", 4) == 0 ||
                     strncmp(receive_buffer, "CWD",  3) == 0 ||
                     strncmp(receive_buffer, "PORT", 4) == 0) {
                printf("unrecognised command\n");
                count = snprintf(send_buffer, BUFFER_SIZE, "502 command not implemented\r\n");
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
                printf("[DEBUG INFO] <-- %s\n", send_buffer);
            }

            //---
            else {
                printf("unrecognised command\n");
                count = snprintf(send_buffer, BUFFER_SIZE, "502 command not implemented\r\n");
                if (count >= 0 && count < BUFFER_SIZE)
                    send(ns, send_buffer, strlen(send_buffer), 0);
            }

        } // end communication loop

        //********************************************************************
        // CLOSE SOCKET
        //********************************************************************
#if defined __unix__ || defined __APPLE__
        close(ns);
#elif defined _WIN32
        closesocket(ns);
#endif
        // getnameinfo replaced inet_ntoa for ipv6 compatibility
        printf("DISCONNECTED from %s\n", client_ip);

    } // end main loop

    printf("\nSERVER SHUTTING DOWN...\n");

#if defined __unix__ || defined __APPLE__
    close(s);
#elif defined _WIN32
    closesocket(s);
    WSACleanup();
#endif

    return 0;
}
