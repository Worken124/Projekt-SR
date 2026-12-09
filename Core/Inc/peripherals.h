/**
  ******************************************************************************
  * @file    peripherals.h
  * @brief   Wspolny modul obslugi peryferiow (wyswietlacz, micro SD, zyroskop)
  ******************************************************************************
  */
#ifndef __PERIPHERALS_H
#define __PERIPHERALS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ===================== Zyroskop (L3GD20, SPI2) ========================== */

/**
 * @brief Odczytuje biezaca predkosc katowa (X/Y/Z) z zyroskopu L3GD20,
 *        calkuje ja w czasie (kat zaczyna sie od 0/0/0 i jest sumowany
 *        przy kazdym wywolaniu: kat += predkosc * dt) i wypisuje predkosc
 *        oraz kat na USART2 (printf). Inicjalizuje czujnik przy pierwszym
 *        wywolaniu (co zeruje rowniez kat startowy).
 *        Wywolywane z przerwania TIM6 (co 10 ms), nie z petli glownej.
 */
void Gyro_ReadAndDisplay(void);

#ifdef __cplusplus
}
#endif

#endif /* __PERIPHERALS_H */
