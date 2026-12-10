/**
  ******************************************************************************
  * @file    parser.h
  * @brief   Parser - wczytywanie programu (karta SD / tekst w RAM) i uruchomienie.
  *
  *          Caly plik jest wczytywany jednym f_read do jednego bufora.
  *          Linie sa dzielone w RAM ('\n' -> '\0', '\r' usuwane), a plik[i]
  *          wskazuje na poczatek i-tej linii w tym buforze.
  *          Reszta parsera widzi to samo co na PC: char **plik i fileLength.
  ******************************************************************************
  */
#ifndef __PARSER_H
#define __PARSER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Program wczytany do RAM: plik[0..fileLength-1], kazda linia zakonczona '\0'. */
extern char **plik;
extern int fileLength;

/** @brief Wypisuje komunikat bledu (printf). */
void error(char *message);

/**
 * @brief Wczytuje plik z karty SD (musi byc juz wykonane f_mount).
 * @retval 1 = sukces, 0 = blad (komunikat wypisany przez error()).
 */
int Parser_LoadFile(const char *sciezka);

/**
 * @brief Wczytuje program z tekstu w pamieci (np. wpisanego w kod).
 *        Tekst jest kopiowany, wiec moze lezec we Flash (literal).
 * @param dlugosc liczba znakow tekstu (bez koncowego '\0').
 * @retval 1 = sukces, 0 = blad.
 */
int Parser_LoadText(const char *tekst, int dlugosc);

/** @brief Zwalnia bufor i tablice plik, zeruje fileLength. */
void Parser_Free(void);

/** @brief Wypisuje wczytany program linia po linii (printf). */
void printFile(void);

/**
 * @brief Odpowiednik main() z wersji na PC: wczytuje plik, wypisuje kod,
 *        uruchamia interpreter i zwalnia pamiec. Wolac z petli glownej,
 *        nigdy z przerwania (TIM6).
 * @retval 1 = sukces, 0 = blad wczytania.
 */
int Parser_Run(const char *sciezka);

#ifdef __cplusplus
}
#endif

#endif /* __PARSER_H */
