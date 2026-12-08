/**
  ******************************************************************************
  * @file    SDHandle.c
  * @brief   Montowanie karty microSD w trybie SPI (SPI1, SD_CS = PE12).
  *          Zawiera tylko to, co jest wymagane do zamontowania systemu plikow
  *          przez FatFs: power-on, inicjalizacje karty (CMD0/CMD8/ACMD41/CMD58/
  *          CMD16) oraz odczyt sektora (CMD17) - potrzebny FatFs do wczytania
  *          sektora rozruchowego w trakcie f_mount().
  ******************************************************************************
  */

#include "SDHandle.h"
#include "spi.h"
#include <stdio.h>
#include <stdbool.h>

#define CMD0    0x40   /* GO_IDLE_STATE */
#define CMD1    0x41   /* SEND_OP_COND (MMC) */
#define CMD8    0x48   /* SEND_IF_COND */
#define CMD16   0x50   /* SET_BLOCKLEN */
#define CMD17   0x51   /* READ_SINGLE_BLOCK */
#define CMD55   0x77   /* APP_CMD */
#define CMD58   0x7A   /* READ_OCR */
#define ACMD41  0x69   /* SD_SEND_OP_COND (po CMD55) */

#define DATA_START_TOKEN 0xFE
#define SECTOR_SIZE       512
#define INIT_TIMEOUT_MS   2000

#define CT_MMC   0x01
#define CT_SD1   0x02
#define CT_SD2   0x04
#define CT_BLOCK 0x08   /* adresowanie blokowe (SDHC/SDXC) */

static uint8_t sd_type = 0;
static bool sd_ready = false;

static void SD_Select(void)
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
}

static void SD_Deselect(void)
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
  uint8_t dummy_tx = 0xFF, dummy_rx;
  HAL_SPI_TransmitReceive(&hspi1, &dummy_tx, &dummy_rx, 1, HAL_MAX_DELAY);
}

static uint8_t SD_TxRx(uint8_t data)
{
  uint8_t rx;
  HAL_SPI_TransmitReceive(&hspi1, &data, &rx, 1, HAL_MAX_DELAY);
  return rx;
}

/* CRC7 (poly 0x09) na pelnej 6-bajtowej ramce - niektore czytniki/karty nie
   trzymaja domyslnego "CRC wylaczone w SPI" i odrzucaja komendy z blednym CRC. */
static uint8_t SD_CRC7(const uint8_t *data, int len)
{
  uint8_t crc = 0;
  for (int i = 0; i < len; i++)
  {
    crc ^= data[i];
    for (int j = 0; j < 8; j++)
    {
      crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x12) : (uint8_t)(crc << 1);
    }
  }
  return crc;
}

/* Wysyla ramke komendy i odczytuje odpowiedz R1 (do 8 prob) */
static uint8_t SD_Cmd(uint8_t cmd, uint32_t arg)
{
  uint8_t frame[6] = {
    cmd,
    (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg,
    0
  };
  frame[5] = SD_CRC7(frame, 5) | 0x01;

  for (int i = 0; i < 6; i++)
  {
    SD_TxRx(frame[i]);
  }

  uint8_t r1 = 0xFF;
  for (int i = 0; i < 8; i++)
  {
    r1 = SD_TxRx(0xFF);
    if ((r1 & 0x80) == 0)
    {
      break;
    }
  }
  return r1;
}

/* Jak SD_Cmd, ale dodatkowo odczytuje 4 bajty odpowiedzi (R7 dla CMD8, R3 dla CMD58) */
static uint32_t SD_CmdResp(uint8_t cmd, uint32_t arg, uint8_t *r1_out)
{
  *r1_out = SD_Cmd(cmd, arg);

  uint32_t resp = 0;
  for (int i = 0; i < 4; i++)
  {
    resp = (resp << 8) | SD_TxRx(0xFF);
  }
  return resp;
}

/* Czeka na token startu danych (0xFE), odbiera 'len' bajtow, odrzuca 2 bajty CRC */
static int SD_ReadDataBlock(uint8_t *buff, uint32_t len)
{
  uint32_t t0 = HAL_GetTick();
  uint8_t token;

  do
  {
    token = SD_TxRx(0xFF);
  } while (token == 0xFF && (HAL_GetTick() - t0) < 200);

  if (token != DATA_START_TOKEN)
  {
    return 0;
  }

  for (uint32_t i = 0; i < len; i++)
  {
    buff[i] = SD_TxRx(0xFF);
  }

  SD_TxRx(0xFF); /* CRC - zignorowane, CRC danych wylaczone w SPI */
  SD_TxRx(0xFF);

  return 1;
}

int SDHandle_Init(void)
{
  uint8_t r1;
  uint32_t resp;
  int sdv2 = 0;

  sd_ready = false;
  sd_type = 0;

  /* Power-on: CS wysoki, >=74 takty SPI przed pierwsza komenda */
  SD_Deselect();
  for (int i = 0; i < 10; i++)
  {
    SD_TxRx(0xFF);
  }

  SD_Select();
  r1 = SD_Cmd(CMD0, 0);
  SD_Deselect();
  if (r1 != 0x01)
  {
    printf("SD: CMD0 blad, r1=0x%02X\r\n", r1);
    return 0;
  }

  SD_Select();
  resp = SD_CmdResp(CMD8, 0x1AA, &r1);
  SD_Deselect();

  if (r1 == 0x01)
  {
    if ((resp & 0xFFF) != 0x1AA)
    {
      printf("SD: CMD8 zle echo=0x%03lX\r\n", (unsigned long)(resp & 0xFFF));
      return 0; /* karta nie obsluguje wymaganego zakresu napiecia */
    }
    sdv2 = 1;
  }
  else if (!(r1 & 0x04))
  {
    printf("SD: CMD8 nieoczekiwany r1=0x%02X\r\n", r1);
    return 0; /* nieoczekiwana odpowiedz na CMD8 */
  }
  /* r1 z bitem "illegal command" -> SDv1/MMC, CMD8 nieznane, sdv2 pozostaje 0 */

  uint32_t t0 = HAL_GetTick();
  do
  {
    SD_Select();
    SD_Cmd(CMD55, 0);
    r1 = SD_Cmd(ACMD41, sdv2 ? (1UL << 30) : 0);
    SD_Deselect();
  } while ((r1 & 0x01) && !(r1 & 0x04) && (HAL_GetTick() - t0) < INIT_TIMEOUT_MS);

  if (r1 != 0x00)
  {
    /* ACMD41 nieobslugiwane - proba CMD1 (starsze karty MMC) */
    t0 = HAL_GetTick();
    do
    {
      SD_Select();
      r1 = SD_Cmd(CMD1, 0);
      SD_Deselect();
    } while ((r1 & 0x01) && (HAL_GetTick() - t0) < INIT_TIMEOUT_MS);

    if (r1 != 0x00)
    {
      printf("SD: ACMD41/CMD1 timeout, ostatnie r1=0x%02X\r\n", r1);
      return 0;
    }
    sd_type = CT_MMC;
  }
  else
  {
    sd_type = sdv2 ? CT_SD2 : CT_SD1;
  }

  if (sd_type == CT_SD2)
  {
    SD_Select();
    resp = SD_CmdResp(CMD58, 0, &r1);
    SD_Deselect();
    if (r1 == 0x00 && (resp & (1UL << 30)))
    {
      sd_type |= CT_BLOCK;
    }
  }

  if (!(sd_type & CT_BLOCK))
  {
    SD_Select();
    r1 = SD_Cmd(CMD16, SECTOR_SIZE);
    SD_Deselect();
    if (r1 != 0x00)
    {
      printf("SD: CMD16 blad, r1=0x%02X\r\n", r1);
      return 0;
    }
  }

  printf("SD: zainicjalizowana, typ=0x%02X\r\n", sd_type);
  sd_ready = true;
  return 1;
}

int SDHandle_IsReady(void)
{
  return sd_ready ? 1 : 0;
}

int SDHandle_ReadSectors(uint8_t *buff, uint32_t sector, uint32_t count)
{
  if (!sd_ready)
  {
    return 0;
  }

  uint32_t addr = (sd_type & CT_BLOCK) ? sector : (sector * SECTOR_SIZE);

  for (; count > 0; count--)
  {
    SD_Select();
    uint8_t r1 = SD_Cmd(CMD17, addr);
    if (r1 != 0x00 || !SD_ReadDataBlock(buff, SECTOR_SIZE))
    {
      SD_Deselect();
      printf("SD: CMD17 blad przy sektorze %lu, r1=0x%02X\r\n", (unsigned long)sector, r1);
      return 0;
    }
    SD_Deselect();

    buff += SECTOR_SIZE;
    sector++;
    addr = (sd_type & CT_BLOCK) ? sector : (sector * SECTOR_SIZE);
  }

  return 1;
}
