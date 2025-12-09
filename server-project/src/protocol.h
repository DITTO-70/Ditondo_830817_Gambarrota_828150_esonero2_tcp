#ifndef PROTOCOL_H_
#define PROTOCOL_H_


#define DEFAULT_SERVER_PORT 56700

#define BUFFER_SIZE 512
#define CITY_MAX_LEN 64
#define REQUEST_SERIALIZED_SIZE (1 + CITY_MAX_LEN)
#define RESPONSE_SERIALIZED_SIZE (sizeof(uint32_t) + sizeof(char) + sizeof(float))
#define QUEUE_SIZE  5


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


float get_temperature(void);
float get_humidity(void);
float get_wind(void);
float get_pressure(void);

int  handle_client(int server_socket, const struct sockaddr_in *client_addr,
                  const char *recv_buffer, int recv_len);
int  is_supported_city(const char *city);
int  validate_request(const weather_request_t *req);
void build_response(const weather_request_t *req, weather_response_t *resp);

#endif
