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
#include <time.h>
#include <ctype.h>
#include "protocol.h"

#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif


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

static float random_in_range(float min, float max) {
    float r = (float)rand() / (float)RAND_MAX;
    return min + r * (max - min);
}


float get_temperature(void) {
    return random_in_range(-10.0f, 40.0f);
}

float get_humidity(void) {
    return random_in_range(20.0f, 100.0f);
}

float get_wind(void) {
    return random_in_range(0.0f, 100.0f);
}

float get_pressure(void) {
    return random_in_range(950.0f, 1050.0f);
}



static int contains_tab(const char *s) {
    while (s && *s) {
        if (*s == '\t') return 1;
        s++;
    }
    return 0;
}

static int has_invalid_city_chars(const char *city) {
    const unsigned char *p = (const unsigned char *)city;
    while (*p) {
        if (*p == ' ') {
            p++;
            continue;
        }
        if (*p == '\t') return 1;
        if (*p < 128 && !isalpha(*p)) return 1; /* accetta caratteri accentati (>127) */
        p++;
    }
    return 0;
}

int is_supported_city(const char *city) {
    char tmp[64];
    size_t i;

    for (i = 0; i < sizeof(tmp) - 1 && city[i] != '\0'; ++i) {
        tmp[i] = (char)tolower((unsigned char)city[i]);
    }
    tmp[i] = '\0';


    if (strcmp(tmp, "bari") == 0) return 1;
    if (strcmp(tmp, "roma") == 0) return 1;
    if (strcmp(tmp, "milano") == 0) return 1;
    if (strcmp(tmp, "napoli") == 0) return 1;
    if (strcmp(tmp, "torino") == 0) return 1;
    if (strcmp(tmp, "palermo") == 0) return 1;
    if (strcmp(tmp, "genova") == 0) return 1;
    if (strcmp(tmp, "bologna") == 0) return 1;
    if (strcmp(tmp, "firenze") == 0) return 1;
    if (strcmp(tmp, "venezia") == 0) return 1;

    return 0;
}

int validate_request(const weather_request_t *req) {
    if (!req) return STATUS_INVALID_REQUEST;

    char type_lower = (char)tolower((unsigned char)req->type);
    if (type_lower != 't' && type_lower != 'h' &&
        type_lower != 'w' && type_lower != 'p') {
        return STATUS_INVALID_REQUEST;
    }

    if (req->city[0] == '\0') {
        return STATUS_INVALID_REQUEST;
    }

    size_t len = strnlen(req->city, CITY_MAX_LEN);
    if (len == 0 || len >= CITY_MAX_LEN) {
        return STATUS_INVALID_REQUEST;
    }
    if (contains_tab(req->city) || has_invalid_city_chars(req->city)) {
        return STATUS_INVALID_REQUEST;
    }

    if (!is_supported_city(req->city)) {
        return STATUS_CITY_NOT_FOUND;
    }

    return STATUS_OK;
}

void build_response(const weather_request_t *req, weather_response_t *resp) {
    int status = validate_request(req);
    resp->status = (unsigned int)status;

    if (status == STATUS_OK) {

        char type_lower = (char)tolower((unsigned char)req->type);
        resp->type = type_lower;
        
        switch (type_lower) {
            case 't':
                resp->value = get_temperature();
                break;
            case 'h':
                resp->value = get_humidity();
                break;
            case 'w':
                resp->value = get_wind();
                break;
            case 'p':
                resp->value = get_pressure();
                break;
            default:

                resp->status = STATUS_INVALID_REQUEST;
                resp->type = '\0';
                resp->value = 0.0f;
                break;
        }
    } else {
        resp->type = '\0';
        resp->value = 0.0f;
    }
}


static void get_ip_string(const struct sockaddr_in *addr, char *buffer, size_t size) {
    if (!addr || !buffer || size == 0) {
        return;
    }

    const char *ip = inet_ntoa(addr->sin_addr);
    if (ip) {
        strncpy(buffer, ip, size - 1);
        buffer[size - 1] = '\0';
    } else {
        strncpy(buffer, "unknown", size - 1);
        buffer[size - 1] = '\0';
    }
}

static void get_host_from_addr(const struct sockaddr_in *addr, char *host, size_t host_size) {
    if (!addr || !host || host_size == 0) return;
    struct hostent *he = gethostbyaddr((const char *)&addr->sin_addr, sizeof(addr->sin_addr), AF_INET);
    const char *name = he ? he->h_name : NULL;
    if (!name) {
        const char *ip = inet_ntoa(addr->sin_addr);
        name = ip ? ip : "unknown";
    }
    strncpy(host, name, host_size - 1);
    host[host_size - 1] = '\0';
}

static int deserialize_request(const char *buffer, int len, weather_request_t *req) {
    if (!buffer || !req || len < 2) return -1;
    req->type = buffer[0];
    int city_len = len - 1;
    if (city_len >= CITY_MAX_LEN) city_len = CITY_MAX_LEN - 1;
    memcpy(req->city, buffer + 1, city_len);
    req->city[city_len] = '\0';
    return 0;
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

static void serialize_response(const weather_response_t *resp, char *buffer, int *len) {
    int offset = 0;
    uint32_t net_status = htonl(resp->status);
    memcpy(buffer + offset, &net_status, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    buffer[offset++] = resp->type;

    uint32_t temp;
    memcpy(&temp, &resp->value, sizeof(float));
    temp = htonl(temp);
    memcpy(buffer + offset, &temp, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    *len = offset;
}

int handle_client(int server_socket, const struct sockaddr_in *client_addr,
                  const char *recv_buffer, int recv_len) {
    weather_request_t req;
    weather_response_t resp;

    memset(&req, 0, sizeof(req));
    if (deserialize_request(recv_buffer, recv_len, &req) != 0) {
        return -1;
    }

    build_response(&req, &resp);

    char resp_buffer[RESPONSE_SERIALIZED_SIZE];
    int resp_len = 0;
    serialize_response(&resp, resp_buffer, &resp_len);

    if (sendto(server_socket, resp_buffer, resp_len, 0,
               (const struct sockaddr *)client_addr, sizeof(*client_addr)) != resp_len) {
        errorhandler("Errore nell'invio dei dati.\n");
        return -1;
    }

    return 0;
}



static void print_usage(const char *progname) {
    printf("Uso: %s [-p port]\n", progname);
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_SERVER_PORT;
    int i;


    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-p") == 0) {
            if (i + 1 >= argc) {
                print_usage(argv[0]);
                return 1;
            }
            port = atoi(argv[++i]);
            if (port <= 0 || port > 65535) {
                printf("Porta non valida.\n");
                return 1;
            }
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

#if defined WIN32

    WSADATA wsa_data;
    int result = WSAStartup(MAKEWORD(2,2), &wsa_data);
    if (result != 0) {
        printf("Errore nell'inizializzazione di Winsock.\n");
        return 1;
    }
#endif


    srand((unsigned int)time(NULL));


    int my_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (my_socket < 0) {
        errorhandler("Errore nella creazione della socket.\n");
        clearwinsock();
        return 1;
    }


    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((unsigned short)port);
    server_addr.sin_addr.s_addr = INADDR_ANY;


    if (bind(my_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        errorhandler("Errore nel binding della socket.\n");
        closesocket(my_socket);
        clearwinsock();
        return 1;
    }


    printf("Server in ascolto sulla porta %d.\n", port);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = (socklen_t)sizeof(client_addr);
        char recv_buffer[REQUEST_SERIALIZED_SIZE];

        int recv_len = recvfrom(my_socket, recv_buffer, sizeof(recv_buffer), 0,
                                (struct sockaddr *)&client_addr, &client_len);
        if (recv_len < 0) {
            errorhandler("Errore nella ricezione dei dati.\n");
            continue;
        }

        char client_ip[INET_ADDRSTRLEN];
        char client_host[BUFFER_SIZE];
        get_ip_string(&client_addr, client_ip, sizeof(client_ip));
        get_host_from_addr(&client_addr, client_host, sizeof(client_host));

        weather_request_t req_preview;
        memset(&req_preview, 0, sizeof(req_preview));
        deserialize_request(recv_buffer, recv_len, &req_preview);

        char city_log[CITY_MAX_LEN];
        format_city_name(city_log, sizeof(city_log), req_preview.city);

        printf("Richiesta ricevuta da %s (ip %s): type='%c', city='%s'\n",
               client_host, client_ip,
               req_preview.type ? req_preview.type : ' ',
               city_log);

        if (handle_client(my_socket, &client_addr, recv_buffer, recv_len) != 0) {
            printf("Errore nella gestione del client.\n");
        }
    }

    closesocket(my_socket);
    clearwinsock();
    return 0;
}
