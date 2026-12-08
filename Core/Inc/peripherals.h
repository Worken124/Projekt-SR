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
#include <stdint.h>

/* ===================== Zyroskop (L3GD20, SPI2, 4-wire) =================== */

/**
 * @brief Inicjalizuje L3GD20 (95 Hz, +-250 dps), kalibruje przesuniecie zera
 *        (plytka musi lezec nieruchomo ok. 0,5 s) i zeruje kat.
 * @retval 1 = sukces (WHO_AM_I poprawne), 0 = blad
 */
int Gyro_Init(void);

/** @brief Odczytuje predkosc katowa X/Y/Z w dps (po odjeciu przesuniecia zera). */
int Gyro_ReadRate(float dps[3]);

/**
 * @brief Odczytuje predkosc i calkuje kat (kat += predkosc * dt).
 *        Wywolywac regularnie, np. co 10 ms w petli glownej.
 */
int Gyro_Update(void);

/** @brief Zwraca skumulowany kat X/Y/Z w stopniach (od ostatniego resetu). */
void Gyro_GetAngle(float deg[3]);

/** @brief Zeruje skumulowany kat. */
void Gyro_ResetAngle(void);

/**
 * @brief Zachowane dla zgodnosci: inicjalizuje przy pierwszym wywolaniu,
 *        potem odpowiada Gyro_Update(). Niczego nie wypisuje.
 */
void Gyro_ReadAndDisplay(void);

/* ============== Akcelerometr (LSM303C, SPI2 w trybie 3-wire) ============= */

/**
 * @brief Inicjalizuje LSM303C (100 Hz, +-2 g, BDU). Czujnik na plytce ma tylko
 *        3-przewodowe SPI (dane na PD4), wiec SPI2 jest na czas kazdej
 *        transakcji przelaczane w tryb 1-liniowy i potem przywracane.
 * @retval 1 = sukces (WHO_AM_I = 0x41), 0 = blad
 */
int Accel_Init(void);

/** @brief Odczytuje przyspieszenie X/Y/Z w g. */
int Accel_Read(float g[3]);

/* ================= Magnetometr (LSM303C, SPI2 3-wire, CS = PC0) ========== */

/** @brief Inicjalizuje magnetometr (10 Hz, +-16 gauss). 1 = WHO_AM_I = 0x3D. */
int Mag_Init(void);

/** @brief Odczytuje pole magnetyczne X/Y/Z w gaussach (Ziemia: ok. 0,25-0,65 G). */
int Mag_Read(float gauss[3]);

/* ========================= Temperatury czujnikow ========================= */

/**
 * @brief Surowe odczyty czujnikow temperatury wbudowanych w MEMS:
 *        raw[0] = L3GD20 (8 bit, -1 LSB/C, bez kalibracji - tylko zmiany),
 *        raw[1] = LSM303C akcelerometr, raw[2] = LSM303C magnetometr.
 *        To temperatura ukladu, nie otoczenia.
 */
void Temps_ReadRaw(int16_t raw[3]);

/** @brief Temperatura ukladu LSM303C w C: z czesci akcelerometru i magnetometru. */
void Temps_ReadC(float *accel_c, float *mag_c);

/* ========================= Joystick ====================================== */

#define JOY_MASK_CENTER  0x01
#define JOY_MASK_LEFT    0x02
#define JOY_MASK_RIGHT   0x04
#define JOY_MASK_UP      0x08
#define JOY_MASK_DOWN    0x10

/** @brief Zwraca maske wcisnietych kierunkow joysticka (JOY_MASK_*). */
uint8_t Joy_Read(void);

/* ============ Probkowanie czujnikow w przerwaniu TIM6 (100 Hz) =========== */

/**
 * @brief Uruchamia probkowanie zyroskopu i akcelerometru co 10 ms w przerwaniu
 *        TIM6 (inicjalizuje czujniki, jesli trzeba). Od tej chwili funkcje
 *        Gyro_* i Accel_* zwracaja ostatnie probki bez dostepu do SPI,
 *        a kat z zyroskopu jest calkowany ze stalym krokiem 10 ms.
 */
int Sensors_Start(void);

/** @brief Zatrzymuje probkowanie (funkcje wracaja do bezposrednich odczytow). */
void Sensors_Stop(void);

/** @brief Wolane z HAL_TIM_PeriodElapsedCallback dla TIM6. Nie wolac recznie. */
void Sensors_Tick(void);

/* ========================= Wyswietlacz LCD (6 znakow) ==================== */

/** @brief Czysci wyswietlacz. */
void Lcd_Clear(void);

/** @brief Wypisuje do 6 znakow tekstu (wyrownanie do lewej). */
void Lcd_Print(const char *text);

/** @brief Wypisuje liczbe calkowita (-99999..999999), wyrownana do prawej. */
int Lcd_PrintInt(int32_t value);

/**
 * @brief Wypisuje liczbe z kropka dziesietna (np. -12.34), wyrownana do prawej.
 * @param decimals liczba miejsc po przecinku (0..4); zmniejszana, gdy brak miejsca
 * @retval 1 = sukces, 0 = liczba nie miesci sie na 6 cyfrach
 */
int Lcd_PrintFloat(float value, uint8_t decimals);

#ifdef __cplusplus
}
#endif

#endif /* __PERIPHERALS_H */
