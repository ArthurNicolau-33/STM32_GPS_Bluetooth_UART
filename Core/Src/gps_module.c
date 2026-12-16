#include "gps_module.h"
#include <string.h>
#include <stdlib.h>

GPS_Data_t GPS_Data = {0.0, 0.0, 0.0f, 0};

#define GPS_BUF_SIZE 128
static char gps_buffer[GPS_BUF_SIZE];
static uint8_t buf_index = 0;

void GPS_ProcessByte(uint8_t rx_byte) {
    if (rx_byte == '$') {
        buf_index = 0;
    }
    if (buf_index < GPS_BUF_SIZE - 1) {
        gps_buffer[buf_index++] = (char)rx_byte;
        if (rx_byte == '\n') {
            gps_buffer[buf_index] = '\0';
            GPS_ParseSentence(gps_buffer);
        }
    } else {
        buf_index = 0;
    }
}

// Função substituta customizada para o strsep, garantindo compilação em qualquer versão de Newlib do STM32
static char* safe_strsep(char **stringp, const char *delim) {
    char *start = *stringp;
    char *p;
    if (start == NULL) return NULL;
    p = strpbrk(start, delim);
    if (p) {
        *p = '\0';
        *stringp = p + 1;
    } else {
        *stringp = NULL;
    }
    return start;
}

void GPS_ParseSentence(char *sentence) {
    if (strncmp(sentence, "$GPRMC", 6) == 0 || strncmp(sentence, "$GNRMC", 6) == 0) {
        char *token;
        char *rest = sentence;
        int field = 0;

        double raw_lat = 0.0, raw_lon = 0.0;
        char lat_dir = 'N', lon_dir = 'W';
        float speed = 0.0f;
        int valid = 0;

        while ((token = safe_strsep(&rest, ",")) != NULL) {
            if (field == 2) {
                if (strcmp(token, "A") == 0) valid = 1;
            }
            else if (field == 3 && strlen(token) > 0) {
                raw_lat = strtod(token, NULL);
            }
            else if (field == 4 && strlen(token) > 0) {
                lat_dir = token[0];
            }
            else if (field == 5 && strlen(token) > 0) {
                raw_lon = strtod(token, NULL);
            }
            else if (field == 6 && strlen(token) > 0) {
                lon_dir = token[0];
            }
            else if (field == 7 && strlen(token) > 0) {
                speed = strtof(token, NULL);
            }
            field++;
        }

        if (valid) {
            int degrees_lat = (int)(raw_lat / 100);
            double minutes_lat = raw_lat - (degrees_lat * 100);
            GPS_Data.latitude = degrees_lat + (minutes_lat / 60.0);
            if (lat_dir == 'S') GPS_Data.latitude = -GPS_Data.latitude;

            int degrees_lon = (int)(raw_lon / 100);
            double minutes_lon = raw_lon - (degrees_lon * 100);
            GPS_Data.longitude = degrees_lon + (minutes_lon / 60.0);
            if (lon_dir == 'W') GPS_Data.longitude = -GPS_Data.longitude;

            GPS_Data.speed_knots = speed;
            GPS_Data.newDataAvailable = 1;
        }
    }
}
