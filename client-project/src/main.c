#if defined WIN32
#include <winsock.h>
#include <windows.h>
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netdb.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include "protocol.h"


#if defined WIN32 && !defined(socklen_t)
typedef int socklen_t;
#endif

void clearwinsock(void) {
#if defined WIN32
    WSACleanup();
#endif
}

void errorhandler(const char *errorMessage) {
    if (errorMessage) {
        printf("%s", errorMessage);
    }
}

static void format_city_name(char *dst, size_t dst_size, const char *src) {
    size_t i;
    if (dst_size == 0) return;
    dst[0] = '\0';

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)src[i];
        if (i == 0 && c < 128 && isalpha(c)) {
            dst[i] = (char)toupper(c);
        } else if (i > 0 && c < 128 && isalpha(c) && isupper(c)) {
            dst[i] = (char)tolower(c);
        } else {
            dst[i] = (char)c;
        }
    }
    dst[i] = '\0';
}


static int contains_tab(const char *s) {
    while (s && *s) {
        if (*s == '\t') return 1;
        s++;
    }
    return 0;
}

static void print_usage(const char *progname) {
    printf("Uso: %s [-s server] [-p port] -r \"type city\"\n", progname);
}

int parse_arguments(int argc, char *argv[],
                    char *server_addr, int *port,
                    char *type, char *city, size_t city_size) {
    int i;

    if (server_addr) {
        strncpy(server_addr, DEFAULT_SERVER_ADDRESS, BUFFER_SIZE - 1);
        server_addr[BUFFER_SIZE - 1] = '\0';
    }
    if (port) {
        *port = DEFAULT_SERVER_PORT;
    }
    if (type) {
        *type = '\0';
    }
    if (city && city_size > 0) {
        city[0] = '\0';
    }

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-s") == 0) {
            if (i + 1 >= argc) {
                print_usage(argv[0]);
                return -1;
            }
            if (server_addr) {
                strncpy(server_addr, argv[++i], BUFFER_SIZE - 1);
                server_addr[BUFFER_SIZE - 1] = '\0';
            } else {
                ++i;
            }
        } else if (strcmp(argv[i], "-p") == 0) {
            if (i + 1 >= argc) {
                print_usage(argv[0]);
                return -1;
            }
            if (port) {
                *port = atoi(argv[++i]);
                if (*port <= 0 || *port > 65535) {
                    printf("Porta non valida.\n");
                    return -1;
                }
            } else {
                ++i;
            }
        } else if (strcmp(argv[i], "-r") == 0) {
            if (i + 1 >= argc) {
                print_usage(argv[0]);
                return -1;
            }
            const char *req = argv[++i];
            if (!req || !req[0]) {
                printf("Richiesta vuota.\n");
                return -1;
            }
            if (contains_tab(req)) {
                printf("La richiesta non può contenere tabulazioni.\n");
                return -1;
            }

            const char *space = strchr(req, ' ');
            if (!space) {
                printf("Formato richiesta non valido: usare \"type city\".\n");
                return -1;
            }

            size_t type_len = (size_t)(space - req);
            while (*space == ' ') space++; /* salta spazi multipli */

            if (type_len != 1) {
                printf("Il tipo della richiesta deve essere un singolo carattere.\n");
                return -1;
            }
            if (!*space) {
                printf("Città mancante nella richiesta.\n");
                return -1;
            }

            if (type) {
                *type = req[0];
            }

            if (city && city_size > 0) {
                size_t len = strnlen(space, CITY_MAX_LEN);
                if (len >= CITY_MAX_LEN) {
                    printf("Il nome della città è troppo lungo (max 63 caratteri).\n");
                    return -1;
                }
                strncpy(city, space, city_size - 1);
                city[city_size - 1] = '\0';
            }
        } else {
            print_usage(argv[0]);
            return -1;
        }
    }

    if (!type || !city) {
        printf("Errore interno di parsing.\n");
        return -1;
    }
    if (*type == '\0' || city[0] == '\0') {
        printf("Parametro -r obbligatorio.\n");
        print_usage(argv[0]);
        return -1;
    }

    if (contains_tab(city)) {
        printf("Il nome della città non può contenere tabulazioni.\n");
        return -1;
    }

    return 0;
}

static int resolve_server_address(const char *server_name, int port,
                                  struct sockaddr_in *out_addr,
                                  char *out_ip, size_t ip_size,
                                  char *out_host, size_t host_size) {
    if (!server_name || !out_addr) return -1;

    memset(out_addr, 0, sizeof(*out_addr));
    out_addr->sin_family = AF_INET;
    out_addr->sin_port = htons((unsigned short)port);

    struct in_addr addr;
    addr.s_addr = inet_addr(server_name);
    if (addr.s_addr == INADDR_NONE) {
        struct hostent *host = gethostbyname(server_name);
        if (host == NULL || host->h_addr_list[0] == NULL) {
            errorhandler("Errore nella risoluzione del nome host.\n");
            return -1;
        }
        addr = *(struct in_addr *)host->h_addr_list[0];
    }

    out_addr->sin_addr = addr;

    if (out_ip && ip_size > 0) {
        const char *ip_str = inet_ntoa(addr);
        if (!ip_str) return -1;
        strncpy(out_ip, ip_str, ip_size - 1);
        out_ip[ip_size - 1] = '\0';
    }

    if (out_host && host_size > 0) {
        struct hostent *rev = gethostbyaddr((const char *)&addr, sizeof(addr), AF_INET);
        const char *name = rev ? rev->h_name : NULL;
        if (!name) {
            name = server_name;
        }
        strncpy(out_host, name, host_size - 1);
        out_host[host_size - 1] = '\0';
    }

    return 0;
}

static void serialize_request(const weather_request_t *req, char *buffer, int *len) {
    int offset = 0;
    buffer[offset++] = req->type;
    size_t city_len = strnlen(req->city, CITY_MAX_LEN);
    memcpy(buffer + offset, req->city, city_len + 1); /* include terminatore */
    offset += (int)(city_len + 1);
    *len = offset;
}

static int deserialize_response(const char *buffer, int len, weather_response_t *resp) {
    if (len < (int)RESPONSE_SERIALIZED_SIZE) {
        return -1;
    }
    int offset = 0;
    uint32_t net_status = 0;
    memcpy(&net_status, buffer + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    resp->status = ntohl(net_status);
    resp->type = buffer[offset++];

    uint32_t temp = 0;
    memcpy(&temp, buffer + offset, sizeof(uint32_t));
    temp = ntohl(temp);
    memcpy(&resp->value, &temp, sizeof(uint32_t));
    return 0;
}

void format_and_print_response(const char *server_host,
                               const char *server_ip,
                               const weather_response_t *resp,
                               const char *city) {
    if (!resp || !server_ip || !city) {
        printf("Risposta non valida.\n");
        return;
    }

    char city_pretty[CITY_MAX_LEN];
    format_city_name(city_pretty, sizeof(city_pretty), city);

    if (resp->status == STATUS_OK) {
        switch (resp->type) {
            case 't':
                printf("Ricevuto risultato dal server %s (ip %s). %s: Temperatura = %.1f°C\n",
                       server_host, server_ip, city_pretty, resp->value);
                break;
            case 'h':
                printf("Ricevuto risultato dal server %s (ip %s). %s: Umidità = %.1f%%\n",
                       server_host, server_ip, city_pretty, resp->value);
                break;
            case 'w':
                printf("Ricevuto risultato dal server %s (ip %s). %s: Vento = %.1f km/h\n",
                       server_host, server_ip, city_pretty, resp->value);
                break;
            case 'p':
                printf("Ricevuto risultato dal server %s (ip %s). %s: Pressione = %.1f hPa\n",
                       server_host, server_ip, city_pretty, resp->value);
                break;
            default:
                printf("Ricevuto risultato dal server %s (ip %s). Risposta non valida\n",
                       server_host, server_ip);
                break;
        }
    } else if (resp->status == STATUS_CITY_NOT_FOUND) {
        printf("Ricevuto risultato dal server %s (ip %s). Città non disponibile\n",
               server_host, server_ip);
    } else if (resp->status == STATUS_INVALID_REQUEST) {
        printf("Ricevuto risultato dal server %s (ip %s). Richiesta non valida\n",
               server_host, server_ip);
    } else {
        printf("Ricevuto risultato dal server %s (ip %s). Risposta non valida\n",
               server_host, server_ip);
    }
}



int main(int argc, char *argv[]) {
    char server_addr[BUFFER_SIZE];
    int port;
    char type;
    char city[CITY_MAX_LEN];
    char server_ip[BUFFER_SIZE];
    char server_name[BUFFER_SIZE];

    if (parse_arguments(argc, argv, server_addr, &port, &type, city, sizeof(city)) != 0) {

        return 1;
    }

#if defined WIN32

    WSADATA wsa_data;
    int result = WSAStartup(MAKEWORD(2,2), &wsa_data);
    if (result != 0) {
        printf("Errore nell'inizializzazione di Winsock.\n");
        return 1;
    }
#endif

    struct sockaddr_in server_sockaddr;
    if (resolve_server_address(server_addr, port, &server_sockaddr,
                               server_ip, sizeof(server_ip),
                               server_name, sizeof(server_name)) != 0) {
        clearwinsock();
        return 1;
    }

    int my_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (my_socket < 0) {
        errorhandler("Errore nella creazione della socket.\n");
        clearwinsock();
        return 1;
    }

    weather_request_t req;
    memset(&req, 0, sizeof(req));
    req.type = (char)tolower((unsigned char)type);
    strncpy(req.city, city, sizeof(req.city) - 1);
    req.city[sizeof(req.city) - 1] = '\0';

    char send_buffer[REQUEST_SERIALIZED_SIZE];
    int send_len = 0;
    serialize_request(&req, send_buffer, &send_len);

    if (sendto(my_socket, send_buffer, send_len, 0,
               (struct sockaddr *)&server_sockaddr, sizeof(server_sockaddr)) != send_len) {
        errorhandler("Errore nell'invio dei dati.\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    char recv_buffer[RESPONSE_SERIALIZED_SIZE];
    struct sockaddr_in from_addr;
    socklen_t from_len = (socklen_t)sizeof(from_addr);
    int recv_len = recvfrom(my_socket, recv_buffer, sizeof(recv_buffer), 0,
                            (struct sockaddr *)&from_addr, &from_len);
    if (recv_len < (int)RESPONSE_SERIALIZED_SIZE) {
        errorhandler("Errore nella ricezione dei dati.\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    weather_response_t resp;
    if (deserialize_response(recv_buffer, recv_len, &resp) != 0) {
        errorhandler("Risposta non valida.\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }

    format_and_print_response(server_name, server_ip, &resp, city);

    closesocket(my_socket);
    clearwinsock();
    return 0;
}
