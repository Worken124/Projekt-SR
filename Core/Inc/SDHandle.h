/**
  ******************************************************************************
  * @file    SDHandle.h
  * @brief   Montowanie karty microSD w trybie SPI (SPI1, SD_CS = PE12).
  ******************************************************************************
  */
#ifndef __SDHANDLE_H
#define __SDHANDLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>
#include <stddef.h>

/**
 * @brief Inicjalizuje karte SD (power-on, CMD0/CMD8/ACMD41/CMD58/CMD16).
 * @retval 1 = sukces, 0 = blad
 */
int SDHandle_Init(void);

/**
 * @brief Zwraca 1, jesli karta jest zainicjalizowana i gotowa.
 */
int SDHandle_IsReady(void);

/**
 * @brief Odczytuje 'count' sektorow (512 B kazdy) od 'sector' do 'buff'.
 *        Wymagane przez FatFs przy montowaniu (odczyt sektora rozruchowego).
 * @retval 1 = sukces, 0 = blad
 */
int SDHandle_ReadSectors(uint8_t *buff, uint32_t sector, uint32_t count);

/**
 * @brief Zlicza pliki (bez katalogow) w katalogu glownym karty.
 */
int SDHandle_FileCount(void);

/**
 * @brief Zwraca (do 'out', max 'outlen' znakow) nazwe pliku o danym indeksie
 *        (0..SDHandle_FileCount()-1) w katalogu glownym karty.
 * @retval 1 = sukces, 0 = brak pliku o takim indeksie
 */
int SDHandle_FileNameAt(int index, char *out, size_t outlen);

/**
 * @brief Wypisuje zawartosc pliku o danym indeksie, linijka po linijce,
 *        na USART2 (printf).
 */
void SDHandle_PrintFile(int index);

#ifdef __cplusplus
}
#endif

#endif /* __SDHANDLE_H */
