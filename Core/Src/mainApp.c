/*
 * mainApp.c
 */

#include "mainApp.h"
#include "sx1276_7_8.h"
#include "gps_module.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define TESTE_APENAS_UART     0
#define TESTE_APENAS_GPS      0
#define TESTE_APENAS_LORA     0
#define TESTE_RECEBE_LORA     0
#define TESTE_LORA_PARA_RASP  0

/* 1 = Injeta detecções simuladas / 0 = Usa o dado real vindo da UART da RPi */
#define SIMULAR_IA_RASP       0

char strBuf[128];
u16 SysTime;
u16 time2_count;
u8 rf_rx_packet_length;
u8 mode;
u8 Freq_Sel;
u8 Power_Sel;
u8 Lora_Rate_Sel;
u8 BandWide_Sel;
u8 Fsk_Rate_Sel;
u8 operation_flag;

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart3;
extern uint8_t rasp_byte;
extern uint8_t gps_byte;

#define RASP_BUF_SIZE 64
static char rasp_data_store[RASP_BUF_SIZE] = "DET:SEM_DADO";
static char rasp_temp_buffer[RASP_BUF_SIZE];
static uint8_t rasp_index = 0;

static uint32_t ultimo_timestamp_ia = 0;

volatile uint32_t lora_tx_count = 0;
volatile uint32_t lora_tx_ok    = 0;

extern u8 sx1276_7_8_LoRaTxPacket(u8 size);
extern u8 sx1276_7_8_LoRaRxPacket(void);
extern u8 sx1276_7_8_LoRaEntryRx(void);

static char static_gps_lat_str[32] = "LAT: 0.000000";
static char static_gps_lon_str[32] = "LON: 0.000000";

void Rasp_ProcessByte(uint8_t rx_byte) {
	if (rx_byte == '\n' || rx_byte == '\r') {
		if (rasp_index > 0) {
			rasp_temp_buffer[rasp_index] = '\0';
			strncpy(rasp_data_store, rasp_temp_buffer, RASP_BUF_SIZE);
			rasp_data_store[RASP_BUF_SIZE - 1] = '\0';
			rasp_index = 0;

			ultimo_timestamp_ia = HAL_GetTick();
			HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
		}
	} else {
		if (rasp_index < RASP_BUF_SIZE - 1) {
			rasp_temp_buffer[rasp_index++] = (char)rx_byte;
		} else {
			rasp_index = 0;
		}
	}
}

void mainApp()
{
	SysTime = 0;
	operation_flag = 0x00;
	mode = 0x01;
	Freq_Sel = 0x00;
	Power_Sel = 0x00;
	Lora_Rate_Sel = 0x01;
	BandWide_Sel = 0x07;
	Fsk_Rate_Sel = 0x00;

	uint8_t sim_index = 0;
	uint32_t tempo_anterior_lora = 0;

	HAL_Delay(500);

	if (TESTE_APENAS_LORA)
	{
		uint32_t n = 0;
		while (1)
		{
			memset((void*)sx1276_7_8Data, 0, 64);
			snprintf((char*)sx1276_7_8Data, 64, "LORA_TESTE:%lu", (unsigned long)n++);

			lora_tx_count++;
			HAL_UART_Transmit(&huart3, (uint8_t*)sx1276_7_8Data, strlen((char*)sx1276_7_8Data), 100);
			HAL_UART_Transmit(&huart3, (uint8_t*)"\n", 1, 10);
			lora_tx_ok++;

			HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
			HAL_Delay(1000);
		}
	}

	// CORREÇÃO: Removido o duplo armamento HAL_UART_Receive_IT que causava HAL_BUSY no GPS!

	ultimo_timestamp_ia = HAL_GetTick();

	while (1)
	{
		if (GPS_Data.newDataAvailable)
		{
			GPS_Data.newDataAvailable = 0;

			char lat_sign = (GPS_Data.latitude < 0) ? '-' : ' ';
			char lon_sign = (GPS_Data.longitude < 0) ? '-' : ' ';

			double lat_abs = (GPS_Data.latitude < 0) ? -GPS_Data.latitude : GPS_Data.latitude;
			double lon_abs = (GPS_Data.longitude < 0) ? -GPS_Data.longitude : GPS_Data.longitude;

			int lat_int = (int)lat_abs;
			int lat_dec = (int)((lat_abs - lat_int) * 1000000.0f);

			int lon_int = (int)lon_abs;
			int lon_dec = (int)((lon_abs - lon_int) * 1000000.0f);

			snprintf(static_gps_lat_str, 32, "LAT:%c%d.%06d", lat_sign, lat_int, lat_dec);
			snprintf(static_gps_lon_str, 32, "LON:%c%d.%06d", lon_sign, lon_int, lon_dec);

			if (SIMULAR_IA_RASP) {
				if (sim_index == 0) {
					strncpy(rasp_data_store, "DET:MINER:0.77", RASP_BUF_SIZE);
				} else if (sim_index == 1) {
					strncpy(rasp_data_store, "DET:PHOMA:0.34", RASP_BUF_SIZE);
				} else {
					strncpy(rasp_data_store, "DET:RUST:0.56", RASP_BUF_SIZE);
				}
				sim_index = (sim_index + 1) % 3;
				ultimo_timestamp_ia = HAL_GetTick();
			}
		}

		if (HAL_GetTick() - ultimo_timestamp_ia >= 2000) {
			strncpy(rasp_data_store, "DET:SEM_DADO", RASP_BUF_SIZE);
		}

		// CORREÇÃO: Transmite periodicamente mesmo que a Raspberry Pi não mande nada (mostra o GPS no Bluetooth)
		if (HAL_GetTick() - tempo_anterior_lora >= 500) {
			tempo_anterior_lora = HAL_GetTick();

			char clean_rasp[RASP_BUF_SIZE];
			strncpy(clean_rasp, rasp_data_store, RASP_BUF_SIZE);
			clean_rasp[RASP_BUF_SIZE - 1] = '\0';

			int colon_count = 0;
			for(int i = 0; clean_rasp[i] != '\0'; i++) {
				if(clean_rasp[i] == ':') {
					colon_count++;
					if(colon_count == 2) {
						clean_rasp[i] = '\0';
						break;
					}
				}
			}

			memset((void*)sx1276_7_8Data, 0, 64);

			snprintf((char*)sx1276_7_8Data, 64, "%s:%s:%s",
					clean_rasp,
					static_gps_lat_str,
					static_gps_lon_str);

			uint8_t packetSize = strlen((char*)sx1276_7_8Data);

			lora_tx_count++;

			HAL_UART_Transmit(&huart3, (uint8_t*)sx1276_7_8Data, packetSize, 100);
			HAL_UART_Transmit(&huart3, (uint8_t*)"\n", 1, 10);

			lora_tx_ok++;

			HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
		}

		HAL_Delay(10);
	}
}
