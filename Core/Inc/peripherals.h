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

/* ================= Akcelerometr (LSM303C, SPI2 3-wire) ================== */

/**
 * @brief Odczytuje biezace przyspieszenie (X/Y/Z) z akcelerometru LSM303C
 *        i wypisuje je w g na USART2 (printf). Inicjalizuje czujnik przy
 *        pierwszym wywolaniu (WHO_AM_I, 100 Hz, BDU, +/-2 g).
 *        Na czas odczytu przelacza SPI2 w tryb 1-line (3-wire), po odczycie
 *        przywraca 2-line, ktorego uzywa zyroskop.
 *        Wywolywane z przerwania TIM6 (co 50. przerwanie = 500 ms).
 */
void Accel_ReadAndDisplay(void);

/* ===================== Wyswietlacz LCD (glass, 6 pol) =================== */

/**
 * @brief Wyswietla napis na LCD: pierwsze 6 znakow od lewej, pozostale pola
 *        wygasza. Male litery sa pokazywane jak wielkie (poza d, m, n);
 *        znaki nieobslugiwane przez sterownik wyswietlaja sie jako puste.
 */
void Lcd_DisplayText(const char *text);

/**
 * @brief Wyswietla liczbe calkowita wyrownana do prawej.
 *        Zakres -99999 .. 999999, poza nim wyswietla "ERR".
 */
void Lcd_DisplayInt(int value);

/**
 * @brief Wyswietla liczbe zmiennoprzecinkowa z 'decimals' miejscami po
 *        przecinku (0..5), zaokraglona, wyrownana do prawej. Kropka nie
 *        zajmuje pola. Gdy liczba sie nie miesci, liczba miejsc po przecinku
 *        jest zmniejszana; gdy nie miesci sie nawet bez nich (lub NaN) - "ERR".
 */
void Lcd_DisplayFloat(float value, uint8_t decimals);

/* ========================= Joystick ===================================== */

/** @brief Zwraca 1, jesli joystick jest wychylony w gore. */
int Joy_Up(void);

/** @brief Zwraca 1, jesli joystick jest wychylony w dol. */
int Joy_Down(void);

/** @brief Zwraca 1, jesli joystick jest wychylony w prawo. */
int Joy_Right(void);

#ifdef __cplusplus
}
#endif

#endif /* __PERIPHERALS_H */
