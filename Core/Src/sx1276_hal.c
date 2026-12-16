#include "main.h"
#include "sx1276_7_8.h"

extern SPI_HandleTypeDef hspi1;

void SPIWrite(uint8_t address, uint8_t data) {
    uint8_t tx_buffer[2];
    tx_buffer[0] = address | 0x80;
    tx_buffer[1] = data;

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi1, tx_buffer, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
}

uint8_t SPIRead(uint8_t address) {
    uint8_t tx_buffer[2];
    uint8_t rx_buffer[2];

    tx_buffer[0] = address & 0x7F;
    tx_buffer[1] = 0x00; // Dummy byte

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(&hspi1, tx_buffer, rx_buffer, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

    return rx_buffer[1];
}

void BurstWrite(uint8_t address, const uint8_t *buffer, uint8_t size) {
    uint8_t tx_buffer[256];
    tx_buffer[0] = address | 0x80;
    for(int i = 0; i < size; i++) {
        tx_buffer[i+1] = buffer[i];
    }

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi1, tx_buffer, size + 1, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
}

void SPIBurstRead(uint8_t address, uint8_t *buffer, uint8_t size) {
    uint8_t tx_buffer[256];
    tx_buffer[0] = address & 0x7F;
    for(int i = 0; i < size; i++) {
        tx_buffer[i+1] = 0x00; // Dummy byte
    }

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(&hspi1, tx_buffer, buffer, size + 1, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
}

uint8_t Get_NIRQ() {
    return HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0);
}

void Reset_LoRa() {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
    HAL_Delay(10);
}
