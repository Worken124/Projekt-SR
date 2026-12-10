/**
  ******************************************************************************
  * @file    parser.c
  * @brief   Parser - wczytywanie programu i uruchomienie (czesc AAA).
  ******************************************************************************
  */

#include "parser.h"
#include "fatfs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char **plik = NULL;
int fileLength = 0;

/* Jeden bufor z cala zawartoscia programu; plik[i] wskazuja do jego wnetrza. */
static char *bufor = NULL;

void error(char *message)
{
  printf("%s", message);
}


void Parser_Free(void)
{
  free(plik);
  free(bufor);
  plik = NULL;
  bufor = NULL;
  fileLength = 0;
}

/**
 * Dzieli bufor[0..dlugosc-1] (bufor[dlugosc] == '\0') na linie.
 * Plik zakonczony '\n' nie daje dodatkowej pustej linii na koncu.
 * Puste linie w srodku zostaja (indeksy linii jak w pliku).
 */
static int splitLines(int dlugosc)
{
  int lines = 0;

  /* Liczenie linii (w RAM, bez ponownego czytania karty). */
  for (int k = 0; k < dlugosc; k++)
  {
    if (bufor[k] == '\n')
    {
      lines++;
    }
  }
  if (dlugosc > 0 && bufor[dlugosc - 1] != '\n')
  {
    lines++; /* ostatnia linia bez '\n' */
  }

  if (lines == 0)
  {
    fileLength = 0;
    return 1;
  }

  plik = malloc(lines * sizeof(char *));
  if (plik == NULL)
  {
    error("Parser: brak pamieci na tablice linii\r\n");
    return 0;
  }

  /* Wskazniki na poczatki linii, '\n' i '\r' zamieniane na '\0'. */
  int i = 0;
  plik[i++] = bufor;
  for (int k = 0; k < dlugosc; k++)
  {
    if (bufor[k] == '\r')
    {
      bufor[k] = '\0';
    }
    else if (bufor[k] == '\n')
    {
      bufor[k] = '\0';
      if (i < lines)
      {
        plik[i++] = &bufor[k + 1];
      }
    }
  }

  fileLength = lines;
  return 1;
}

int Parser_LoadText(const char *tekst, int dlugosc)
{
  Parser_Free();

  bufor = malloc(dlugosc + 1);
  if (bufor == NULL)
  {
    error("Parser: brak pamieci na bufor\r\n");
    return 0;
  }
  memcpy(bufor, tekst, dlugosc);
  bufor[dlugosc] = '\0';

  if (!splitLines(dlugosc))
  {
    Parser_Free();
    return 0;
  }
  return 1;
}

int Parser_LoadFile(const char *sciezka)
{
  FIL f;
  UINT przeczytane = 0;

  Parser_Free();

  FRESULT fr = f_open(&f, sciezka, FA_READ);
  if (fr != FR_OK)
  {
    printf("Parser: nie mozna otworzyc %s, kod=%d\r\n", sciezka, fr);
    return 0;
  }

  UINT dlugosc = (UINT)f_size(&f);
  bufor = malloc(dlugosc + 1);
  if (bufor == NULL)
  {
    printf("Parser: brak pamieci na plik (%u B)\r\n", dlugosc);
    f_close(&f);
    return 0;
  }

  fr = f_read(&f, bufor, dlugosc, &przeczytane);
  f_close(&f);
  if (fr != FR_OK || przeczytane != dlugosc)
  {
    printf("Parser: blad odczytu %s, kod=%d\r\n", sciezka, fr);
    Parser_Free();
    return 0;
  }
  bufor[dlugosc] = '\0';

  if (!splitLines((int)dlugosc))
  {
    Parser_Free();
    return 0;
  }
  return 1;
}

void printFile(void)
{
  for (int i = 0; i < fileLength; i++)
  {
    printf("%s\r\n", plik[i]);
  }
}


int Parser_Run(const char *sciezka)
{
  if (!Parser_LoadFile(sciezka))
  {
    return 0;
  }

  printf("Kod:\r\n\r\n");
  printFile();
  printf("\r\nWynik dzialania:\r\n\r\n");

  /* TODO: reszta parsera (na pozniej):
   *   memControler.MemoryStart = NULL;
   *   currentCodeLvl = 0;
   *   parseCodeRegion(0, 0);
   */

  Parser_Free();
  return 1;
}

/* ===== TEST (do usuniecia razem z #define PARSER_SELFTEST w parser.h) ===== */
#ifdef PARSER_SELFTEST

static int selftest_bledy;

static void selftest_check(int warunek, const char *opis)
{
  printf("PARSER_SELFTEST: %s %s\r\n", warunek ? "OK  " : "BLAD", opis);
  if (!warunek)
  {
    selftest_bledy++;
  }
}

void Parser_SelfTest(void)
{
  /* Program z koncowkami LF i CRLF, pusta linia w srodku, wciecia
   * i '\n' na koncu pliku (na PC dawalo to jedna linie za duzo). */
  static const char program[] =
      "x = 5\r\n"
      "if (x == 5)\n"
      "\tprint x\r\n"
      "\n"
      "end\n";
  static const char *oczekiwane[] = { "x = 5", "if (x == 5)", "\tprint x", "", "end" };
  const int n = sizeof(oczekiwane) / sizeof(oczekiwane[0]);

  selftest_bledy = 0;
  printf("\r\nPARSER_SELFTEST: start\r\n");

  /* 1. Tekst wpisany w kod. */
  selftest_check(Parser_LoadText(program, sizeof(program) - 1), "Parser_LoadText zwraca 1");
  selftest_check(fileLength == n, "fileLength == 5");
  for (int i = 0; i < n && i < fileLength; i++)
  {
    char opis[48];
    snprintf(opis, sizeof(opis), "plik[%d] == \"%s\"", i, oczekiwane[i]);
    selftest_check(strcmp(plik[i], oczekiwane[i]) == 0, opis);
  }
  printf("PARSER_SELFTEST: printFile:\r\n");
  printFile();

  /* 2. Ostatnia linia bez '\n'. */
  Parser_LoadText("a\nb", 3);
  selftest_check(fileLength == 2 && strcmp(plik[1], "b") == 0, "ostatnia linia bez \\n");

  /* 3. Pusty tekst. */
  selftest_check(Parser_LoadText("", 0) && fileLength == 0, "pusty tekst -> 0 linii");

  /* 4. Zwolnienie pamieci. */
  Parser_Free();
  selftest_check(plik == NULL && fileLength == 0, "Parser_Free zeruje plik i fileLength");

  /* 5. Brak pliku / brak karty: blad zamiast zawieszenia. */
  selftest_check(Parser_Run("brak.txt") == 0 && fileLength == 0, "Parser_Run bez pliku zwraca 0");

  printf("PARSER_SELFTEST: koniec, bledow: %d -> %s\r\n\r\n",
         selftest_bledy, selftest_bledy ? "BLAD" : "OK");
}

#endif /* PARSER_SELFTEST */
