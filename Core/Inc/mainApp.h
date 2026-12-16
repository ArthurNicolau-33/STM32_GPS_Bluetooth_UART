/*
 * mainApp.h
 */

#ifndef MAINAPP_H_
#define MAINAPP_H_

#include "stm32f1xx_hal.h"
#include "sx1276_7_8.h"

// Declarações externas das variáveis de controle de transmissão
extern char strBuf[128];
extern u16 SysTime;
extern u16 time2_count;
extern u8 rf_rx_packet_length;

void mainApp();

#endif /* MAINAPP_H_ */
