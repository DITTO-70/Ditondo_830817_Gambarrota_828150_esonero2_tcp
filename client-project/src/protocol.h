#ifndef PROTOCOL_H_
#define PROTOCOL_H_

#include <stddef.h>

#define DEFAULT_SERVER_ADDRESS "localhost"
#define DEFAULT_SERVER_PORT    56700

#define BUFFER_SIZE 512
#define CITY_MAX_LEN 64
#define REQUEST_SERIALIZED_SIZE (1 + CITY_MAX_LEN)
#define RESPONSE_SERIALIZED_SIZE (sizeof(uint32_t) + sizeof(char) + sizeof(float))


typedef struct {
    char type;
    char city[CITY_MAX_LEN];
} weather_request_t;


#define STATUS_OK              0
#define STATUS_CITY_NOT_FOUND  1
#define STATUS_INVALID_REQUEST 2


typedef struct {
    unsigned int status;
    char         type;
    float        value;
} weather_response_t;


int  parse_arguments(int argc, char *argv[],
                     char *server_addr, int *port,
                     char *type, char *city, size_t city_size);

void format_and_print_response(const char *server_host,
                               const char *server_ip,
                               const weather_response_t *resp,
                               const char *city);

#endif
