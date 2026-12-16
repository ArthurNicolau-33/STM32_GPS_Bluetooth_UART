/*
 * sx1276_7_8.c
 *
 * VERSÃO ATUALIZADA E CORRIGIDA (XL1278 - 433MHz)
 * - Removido códigos de teste de alta frequência (915MHz)
 * - Frequência cravada em 433.000 MHz (0x6C8000)
 * - Sync Word configurado explicitamente em 0x34 para alinhar com o ESP32
 * - Tabela de potência configurada para PA_BOOST (obrigatório para XL1278)
 */

#include "sx1276_7_8.h"
#include <string.h>

/************************ Descrição da Pinagem ********************
	STM32F103C8t6		LORA XL1278 / RA-01
		PA7			-	MOSI
		PA6			-	MISO
		PA5			-	SCK
		PA4			- 	NSS
		PA3			-	DIO1
		PA2			-	DIO0
		PA1			-	RESET
		3.3v		-	3.3v
		GND			- 	GND
*******************************************************************/

// Variáveis de controle globais externas utilizadas no mainApp.c
extern u16 SysTime;
extern u8 Lora_Rate_Sel;
extern u8 BandWide_Sel;

// Definições de constantes locais da biblioteca antiga
#define CR        1    // Coding Rate 4/5
#define SPI_CRC   1    // Habilita CRC do LoRa

const u8 sx1276_7_8SpreadFactorTbl[7] = { 6, 7, 8, 9, 10, 11, 12 };
const u8 sx1276_7_8LoRaBwTbl[10]      = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

/* TABELA DE POTÊNCIA ORIGINAL (PA_BOOST)
 * Obrigatória para o módulo XL1278 jogar o sinal no pino físico da antena! */
const u8 sx1276_7_8PowerTbl[4] =
{
  0xFF,                   // 20dbm
  0xFC,                   // 17dbm
  0xF9,                   // 14dbm
  0xF6,                   // 11dbm
};

// Buffer de dados global de transmissão
u8 sx1276_7_8Data[64] = {"TX_WT Lora sx1276_7_8"};
u8 RxData[64];

/**********************************************************
** Name:     sx1276_7_8_Standby
**********************************************************/
void sx1276_7_8_Standby(void)
{
  SPIWrite(LR_RegOpMode, 0x09); // Standby / Low Frequency Mode
}

/**********************************************************
** Name:     sx1276_7_8_Sleep
**********************************************************/
void sx1276_7_8_Sleep(void)
{
  SPIWrite(LR_RegOpMode, 0x08); // Sleep / Low Frequency Mode
}

/**********************************************************
** Name:     sx1276_7_8_EntryLoRa
**********************************************************/
void sx1276_7_8_EntryLoRa(void)
{
  SPIWrite(LR_RegOpMode, 0x88); // LoRa Mode / Low Frequency Mode
}

/**********************************************************
** Name:     sx1276_7_8_LoRaClearIrq
**********************************************************/
void sx1276_7_8_LoRaClearIrq(void)
{
  SPIWrite(LR_RegIrqFlags, 0xFF);
}

/**********************************************************
** Name:     sx1276_7_8_Config (FUNÇÃO DE CONFIGURAÇÃO PRINCIPAL)
**********************************************************/
void sx1276_7_8_Config(void)
{
  sx1276_7_8_Sleep();
  HAL_Delay(10);

  // 1. Coloca o rádio no modo LoRa (Frequência Baixa)
  sx1276_7_8_EntryLoRa();

  // 2. FORÇA A FREQUÊNCIA EM EXATOS 433.000 MHz (Evita bugs de arrays/variáveis)
  SPIWrite(0x06, 0x6C); // RegFrfMsb
  SPIWrite(0x07, 0x00); // RegFrfMid
  SPIWrite(0x08, 0x00); // RegFrfLsb

  // 3. CASAMENTO DE SYNC WORD COM O ESP32 (0x34)
  SPIWrite(0x39, 0x34); // LR_RegSyncWord = 0x34 (Impede o ESP32 de descartar o pacote)

  // 4. Configuração de Potência Máxima no pino correto (PA_BOOST)
  SPIWrite(LR_RegPaConfig, sx1276_7_8PowerTbl[0]); // Seleciona 0xFF (20dBm)

  SPIWrite(LR_RegOcp, 0x0B); // Fecha Proteção de Sobrecarga (Ocp)
  SPIWrite(LR_RegLna, 0x23); // Ganho Máximo LNA Enable

  // Configuração automática de Bandwidth e Spreading Factor baseada nas variáveis do mainApp
  if(sx1276_7_8SpreadFactorTbl[Lora_Rate_Sel] == 6)
  {
    u8 tmp;
    SPIWrite(LR_RegModemConfig1, ((sx1276_7_8LoRaBwTbl[BandWide_Sel] << 4) + (CR << 1) + 0x01));
    SPIWrite(LR_RegModemConfig2, ((sx1276_7_8SpreadFactorTbl[Lora_Rate_Sel] << 4) + (SPI_CRC << 2) + 0x03));

    tmp = SPIRead(0x31);
    tmp &= 0xF8;
    tmp |= 0x05;
    SPIWrite(0x31, tmp);
    SPIWrite(0x37, 0x0C);
  }
  else
  {
    SPIWrite(LR_RegModemConfig1, ((sx1276_7_8LoRaBwTbl[BandWide_Sel] << 4) + (CR << 1) + 0x00)); // Explicit Header Mode
    SPIWrite(LR_RegModemConfig2, ((sx1276_7_8SpreadFactorTbl[Lora_Rate_Sel] << 4) + (SPI_CRC << 2) + 0x03));
  }

  SPIWrite(LR_RegSymbTimeoutLsb, 0xFF); // Timeout máximo
  SPIWrite(LR_RegPreambleMsb, 0x00);
  SPIWrite(LR_RegPreambleLsb, 12);      // Preâmbulo padrão de 12 símbolos

  SPIWrite(REG_LR_DIOMAPPING2, 0x01);   // Mapeamento DIO5/DIO4

  sx1276_7_8_Standby(); // Deixa o chip pronto e estável em Standby
}

/**********************************************************
** Name:     sx1276_7_8_LoRaTxPacket (TRANSMISSÃO DINÂMICA)
**********************************************************/
u8 sx1276_7_8_LoRaTxPacket(u8 size)
{
  // Registra o tamanho dinâmico real da String
  SPIWrite(LR_RegPayloadLength, size);

  // Reseta ponteiros de memória interna do FIFO do rádio
  SPIWrite(LR_RegFifoTxBaseAddr, 0x00);
  SPIWrite(LR_RegFifoAddrPtr, 0x00);

  // Escreve os bytes reais do buffer no FIFO do chip
  BurstWrite(LR_RegFifo, (const uint8_t*)sx1276_7_8Data, size);

  // Coloca o rádio fisicamente no modo de Transmissão (Modo estável do XL1278)
  SPIWrite(LR_RegOpMode, 0x83);

  // Aguarda em Hardware a flag de TxDone (Confirmação de que as ondas de RF saíram)
  while((SPIRead(LR_RegIrqFlags) & 0x08) == 0x00);

  // Limpa a flag de interrupção TxDone
  SPIWrite(LR_RegIrqFlags, 0x08);

  // Retorna o rádio para Standby para proteger os buffers e economizar energia
  SPIWrite(LR_RegOpMode, 0x81);

  return 0;
}

/**********************************************************
** Name:     sx1276_7_8_LoRaEntryTx
**********************************************************/
u8 sx1276_7_8_LoRaEntryTx(void)
{
  u8 addr, temp;

  sx1276_7_8_Config();

  SPIWrite(REG_LR_PADAC, 0x87); // Habilita o amplificador de potência PA_BOOST
  SPIWrite(LR_RegHopPeriod, 0x00);
  SPIWrite(REG_LR_DIOMAPPING1, 0x41); // DIO0=01 (Gera pulso físico no pino quando TxDone acabar)

  sx1276_7_8_LoRaClearIrq();
  SPIWrite(LR_RegIrqFlagsMask, 0xF7); // Abre máscara da interrupção de envio

  addr = SPIRead(LR_RegFifoTxBaseAddr);
  SPIWrite(LR_RegFifoAddrPtr, addr);

  SysTime = 0;
  while(1)
  {
    temp = SPIRead(LR_RegPayloadLength);
    if(temp != 0)
    {
      break;
    }
    if(SysTime >= 3)
      return 0;
  }
  return 0;
}

/**********************************************************
** As funções abaixo são complementares de recepção/RSSI
**********************************************************/
u8 sx1276_7_8_LoRaEntryRx(void)
{
  u8 addr;
  sx1276_7_8_Config();
  SPIWrite(REG_LR_PADAC, 0x84);
  SPIWrite(LR_RegHopPeriod, 0xFF);
  SPIWrite(REG_LR_DIOMAPPING1, 0x01);
  SPIWrite(LR_RegIrqFlagsMask, 0x3F);
  sx1276_7_8_LoRaClearIrq();
  SPIWrite(0x30, 1 << 7);
  SPIWrite(LR_RegPayloadLength, 21);
  addr = SPIRead(LR_RegFifoRxBaseAddr);
  SPIWrite(LR_RegFifoAddrPtr, addr);
  SPIWrite(LR_RegOpMode, 0x8D);
  SysTime = 0;
  while(1)
  {
    if((SPIRead(LR_RegModemStat) & 0x04) == 0x04)
      break;
    if(SysTime >= 3)
      return 0;
  }
  return 0;
}

u8 sx1276_7_8_LoRaReadRSSI(void)
{
  u16 temp = 10;
  temp = SPIRead(LR_RegRssiValue);
  temp = temp + 127 - 137;
  return (u8)temp;
}

u8 sx1276_7_8_LoRaRxPacket(void)
{
  u8 i;
  u8 addr;
  u8 packet_size;

  if(Get_NIRQ())
  {
    for(i = 0; i < 32; i++)
      RxData[i] = 0x00;

    addr = SPIRead(LR_RegFifoRxCurrentaddr);
    SPIWrite(LR_RegFifoAddrPtr, addr);
    if(sx1276_7_8SpreadFactorTbl[Lora_Rate_Sel] == 6)
      packet_size = 21;
    else
      packet_size = SPIRead(LR_RegRxNbBytes);
    SPIBurstRead(0x00, RxData, packet_size);

    sx1276_7_8_LoRaClearIrq();
  }
  else
    return(0);
  return(1);
}

u8 sx1276_7_8_ReadRSSI(void)
{
  u8 temp = 0xff;
  temp = SPIRead(0x11);
  temp >>= 1;
  temp = 127 - temp;
  return temp;
}
