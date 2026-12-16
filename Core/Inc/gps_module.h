#ifndef GPS_MODULE_H_
#define GPS_MODULE_H_

#include "main.h"

typedef struct {
    double latitude;
    double longitude;
    float speed_knots;
    uint8_t newDataAvailable;
} GPS_Data_t;

extern GPS_Data_t GPS_Data;

void GPS_ProcessByte(uint8_t rx_byte);
void GPS_ParseSentence(char *sentence);

#endif /* GPS_MODULE_H_ */
