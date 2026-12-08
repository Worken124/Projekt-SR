/**
  ******************************************************************************
  * @file    peripherals.c
  * @brief   Obsluga peryferiow plytki STM32L476G-DISCO:
  *          - zyroskop L3GD20 (SPI2, 4-wire, CS = PD7),
  *          - akcelerometr LSM303C (SPI2, 3-wire na PD4, CS = PE0),
  *          - magnetometr LSM303C (SPI2, 3-wire na PD4, CS = PC0),
  *          - temperatury czujnikow MEMS, joystick (PA0-PA3, PA5),
  *          - probkowanie czujnikow w przerwaniu TIM6 (100 Hz),
  *          - wyswietlacz LCD (BSP glass LCD).
  *          Objasnienie kodu: Claude Doc "Objasnienie kodu - peryferia".
  ******************************************************************************
  */

#include "peripherals.h"
#include "spi.h"
#include "tim.h"
#include "stm32l476g_discovery_glass_lcd.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

/* ============ Probkowanie w przerwaniu TIM6 (100 Hz) ===================== */

#define SAMPLE_DT          0.01f     /* okres TIM6: 80 MHz / 8000 / 100 */


static volatile bool sampling = false;   /* true = dane odswieza przerwanie TIM6 */
static float s_rate[3];                  /* ostatnia predkosc katowa [dps] */
static float s_acc[3];                   /* ostatnie przyspieszenie [g] */
static float s_mag[3];                   /* ostatnie pole magnetyczne [gauss], co 100 ms */
static int16_t s_temp_raw[3];            /* surowe temperatury: zyro, akcel, magn, co 1 s */
static uint32_t s_tick_count = 0;

/* Blokada wspoldzielonych danych i SPI2 przed przerwaniem TIM6 */
static void Sampling_Lock(void)   { if (sampling) HAL_NVIC_DisableIRQ(TIM6_DAC_IRQn); }
static void Sampling_Unlock(void) { if (sampling) HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn); }

/* ===================== Zyroskop ========================== */

#define L3GD20_REG_WHO_AM_I     0x0F
#define L3GD20_REG_CTRL_REG1    0x20
#define L3GD20_REG_CTRL_REG4    0x23
#define L3GD20_REG_OUT_X_L      0x28

#define L3GD20_WHO_AM_I_VALUE   0xD4
#define L3GD20_H_WHO_AM_I_VALUE 0xD7

#define L3GD20_READ_BIT         0x80
#define L3GD20_AUTOINCR_BIT     0x40

#define L3GD20_SENSITIVITY_250DPS 0.00875f   /* dps / LSB */
#define GYRO_CALIB_SAMPLES        50         /* x 10 ms = 0,5 s */

static bool gyro_initialized = false;
static float gyro_bias[3] = { 0.0f, 0.0f, 0.0f };
static float gyro_angle[3] = { 0.0f, 0.0f, 0.0f };
static uint32_t gyro_last_tick = 0;

static void L3GD20_CS(GPIO_PinState state)
{
  HAL_GPIO_WritePin(GYRO_CS_GPIO_Port, GYRO_CS_Pin, state);
}

static uint8_t L3GD20_ReadReg(uint8_t reg)
{
  uint8_t tx[2] = { (uint8_t)(reg | L3GD20_READ_BIT), 0xFF };
  uint8_t rx[2] = { 0 };

  L3GD20_CS(GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi2, tx, rx, 2, HAL_MAX_DELAY);
  L3GD20_CS(GPIO_PIN_SET);

  return rx[1];
}

static void L3GD20_WriteReg(uint8_t reg, uint8_t value)
{
  uint8_t tx[2] = { (uint8_t)(reg & 0x7F), value };
  uint8_t rx[2] = { 0 };

  L3GD20_CS(GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi2, tx, rx, 2, HAL_MAX_DELAY);
  L3GD20_CS(GPIO_PIN_SET);
}

static int L3GD20_ReadXYZRaw(int16_t raw[3])
{
  uint8_t tx[7] = { 0 };
  uint8_t rx[7] = { 0 };

  tx[0] = L3GD20_REG_OUT_X_L | L3GD20_READ_BIT | L3GD20_AUTOINCR_BIT;

  L3GD20_CS(GPIO_PIN_RESET);
  HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(&hspi2, tx, rx, 7, 10);
  L3GD20_CS(GPIO_PIN_SET);

  raw[0] = (int16_t)((rx[2] << 8) | rx[1]); /* X */
  raw[1] = (int16_t)((rx[4] << 8) | rx[3]); /* Y */
  raw[2] = (int16_t)((rx[6] << 8) | rx[5]); /* Z */

  return (st == HAL_OK) ? 1 : 0;
}

int Gyro_Init(void)
{
  int ok = 1;
  uint8_t who = L3GD20_ReadReg(L3GD20_REG_WHO_AM_I);

  if (who != L3GD20_WHO_AM_I_VALUE && who != L3GD20_H_WHO_AM_I_VALUE)
  {
    printf("Gyro: nieoczekiwany WHO_AM_I=0x%02X (oczekiwano 0xD4/0xD7)\r\n", who);
    ok = 0;
  }

  /* CTRL_REG1: ODR 95 Hz, PD = 1 (normal mode), osie X/Y/Z wlaczone */
  L3GD20_WriteReg(L3GD20_REG_CTRL_REG1, 0x0F);
  /* CTRL_REG4: zakres +-250 dps */
  L3GD20_WriteReg(L3GD20_REG_CTRL_REG4, 0x00);

  /* Kalibracja przesuniecia zera - plytka musi byc nieruchoma */
  float sum[3] = { 0.0f, 0.0f, 0.0f };
  int16_t raw[3];
  HAL_Delay(20);
  for (int i = 0; i < GYRO_CALIB_SAMPLES; i++)
  {
    L3GD20_ReadXYZRaw(raw);
    for (int k = 0; k < 3; k++)
    {
      sum[k] += raw[k] * L3GD20_SENSITIVITY_250DPS;
    }
    HAL_Delay(10);
  }
  for (int k = 0; k < 3; k++)
  {
    gyro_bias[k] = sum[k] / GYRO_CALIB_SAMPLES;
  }

  gyro_initialized = true;
  Gyro_ResetAngle();

  return ok;
}

static int Gyro_ReadRateDirect(float dps[3])
{
  int16_t raw[3];

  if (!L3GD20_ReadXYZRaw(raw))
  {
    return 0;
  }
  for (int k = 0; k < 3; k++)
  {
    dps[k] = raw[k] * L3GD20_SENSITIVITY_250DPS - gyro_bias[k];
  }
  return 1;
}

int Gyro_ReadRate(float dps[3])
{
  if (!sampling)
  {
    return Gyro_ReadRateDirect(dps);
  }
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    dps[k] = s_rate[k];
  }
  Sampling_Unlock();
  return 1;
}

int Gyro_Update(void)
{
  float dps[3];

  if (sampling)
  {
    return 1;   /* kat liczy przerwanie TIM6 */
  }
  if (!gyro_initialized)
  {
    Gyro_Init();
  }
  if (!Gyro_ReadRateDirect(dps))
  {
    return 0;
  }

  uint32_t now_tick = HAL_GetTick();
  float dt = (now_tick - gyro_last_tick) / 1000.0f;
  gyro_last_tick = now_tick;

  for (int k = 0; k < 3; k++)
  {
    gyro_angle[k] += dps[k] * dt;
  }
  return 1;
}

void Gyro_GetAngle(float deg[3])
{
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    deg[k] = gyro_angle[k];
  }
  Sampling_Unlock();
}

void Gyro_ResetAngle(void)
{
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    gyro_angle[k] = 0.0f;
  }
  gyro_last_tick = HAL_GetTick();
  Sampling_Unlock();
}

void Gyro_ReadAndDisplay(void)
{
  Gyro_Update();
}

/* ============== Akcelerometr LSM303C (SPI2 3-wire) ======================= */

#define LSM303C_REG_WHO_AM_I_A  0x0F
#define LSM303C_REG_CTRL_REG1_A 0x20
#define LSM303C_REG_CTRL_REG4_A 0x23
#define LSM303C_REG_OUT_X_L_A   0x28

#define LSM303C_WHO_AM_I_A_VALUE 0x41
#define LSM303C_READ_BIT         0x80

/* CTRL_REG1_A: ODR 100 Hz (011), BDU = 1, osie X/Y/Z wlaczone */
#define LSM303C_CTRL1_VALUE      0x3F
/* CTRL_REG4_A: +-2 g, IF_ADD_INC = 1, I2C_DISABLE = 1, SIM = 1 (odczyt po SPI) */
#define LSM303C_CTRL4_VALUE      0x07

#define LSM303C_SENSITIVITY_2G   0.000061f   /* g / LSB */
#define LSM303C_REG_TEMP_L_A     0x0B

/* Magnetometr LSM303C (ten sam uklad, osobny CS = PC0) */
#define LSM303C_REG_WHO_AM_I_M   0x0F
#define LSM303C_REG_CTRL_REG1_M  0x20
#define LSM303C_REG_CTRL_REG2_M  0x21
#define LSM303C_REG_CTRL_REG3_M  0x22
#define LSM303C_REG_CTRL_REG4_M  0x23
#define LSM303C_REG_CTRL_REG5_M  0x24
#define LSM303C_REG_OUT_X_L_M    0x28
#define LSM303C_REG_TEMP_L_M     0x2E
#define LSM303C_WHO_AM_I_M_VALUE 0x3D
#define LSM303C_MAG_SENSITIVITY  0.00058f    /* gauss / LSB przy +-16 gauss */

#define L3GD20_REG_OUT_TEMP      0x26

#define SPI_BIDI_MASK (SPI_CR1_RXONLY | SPI_CR1_BIDIMODE | SPI_CR1_BIDIOE)

/* Zatrzymuje SPI2 po transferach HAL i oproznia FIFO odbiorcze */
static void SPI2_Stop(void)
{
  SPI_TypeDef *spi = hspi2.Instance;

  while (spi->SR & SPI_SR_BSY) { }
  __HAL_SPI_DISABLE(&hspi2);
  while (spi->SR & SPI_SR_RXNE)
  {
    (void)*(__IO uint8_t *)&spi->DR;
  }
}

/* Wysyla jeden bajt po linii danych w trybie 1-liniowym (nadawanie) */
static void SPI2_3W_Write(uint8_t byte)
{
  SPI_TypeDef *spi = hspi2.Instance;

  MODIFY_REG(spi->CR1, SPI_BIDI_MASK, SPI_CR1_BIDIMODE | SPI_CR1_BIDIOE);
  __HAL_SPI_ENABLE(&hspi2);
  while (!(spi->SR & SPI_SR_TXE)) { }
  *(__IO uint8_t *)&spi->DR = byte;
  while (spi->SR & SPI_SR_FTLVL) { }
  while (spi->SR & SPI_SR_BSY) { }
  __HAL_SPI_DISABLE(&hspi2);
}

/*
 * Odbiera jeden bajt w trybie 1-liniowym (odbior). Master w tym trybie
 * taktuje od razu po wlaczeniu SPI; wylaczenie w trakcie pierwszego bajtu
 * konczy transfer po tym bajcie (RM0351, procedura receive-only) - tak samo
 * robi BSP ST. Przy SPI2 = 5 MHz jeden bajt to ok. 128 taktow CPU.
 */
static uint8_t SPI2_3W_Read(void)
{
  SPI_TypeDef *spi = hspi2.Instance;
  uint8_t value;

  MODIFY_REG(spi->CR1, SPI_BIDI_MASK, SPI_CR1_BIDIMODE);
  __HAL_SPI_ENABLE(&hspi2);
  __DSB();
  __DSB();
  __DSB();
  __DSB();
  __HAL_SPI_DISABLE(&hspi2);

  uint32_t t0 = HAL_GetTick();
  while (!(spi->SR & SPI_SR_RXNE))
  {
    if ((HAL_GetTick() - t0) > 2)
    {
      return 0xFF;
    }
  }
  value = *(__IO uint8_t *)&spi->DR;
  while (spi->SR & SPI_SR_BSY) { }

  /* Wyrzuc ewentualny nadmiarowy bajt */
  while (spi->SR & SPI_SR_RXNE)
  {
    (void)*(__IO uint8_t *)&spi->DR;
  }
  return value;
}

/* Przywraca SPI2 do trybu 2-liniowego (full duplex) dla zyroskopu */
static void SPI2_Restore(void)
{
  CLEAR_BIT(hspi2.Instance->CR1, SPI_BIDI_MASK);
  /* SPE zostaje wylaczone - HAL wlaczy SPI przy nastepnym transferze */
}

/* Zapis/odczyt rejestru LSM303C po SPI 3-wire; cs_port/cs_pin wybiera
   czesc ukladu: akcelerometr (XL_CS, PE0) albo magnetometr (MAG_CS, PC0). */
static void LSM303C_Write(GPIO_TypeDef *cs_port, uint16_t cs_pin, uint8_t reg, uint8_t value)
{
  SPI2_Stop();
  HAL_GPIO_WritePin(cs_port, cs_pin, GPIO_PIN_RESET);
  SPI2_3W_Write(reg & 0x7F);
  SPI2_3W_Write(value);
  HAL_GPIO_WritePin(cs_port, cs_pin, GPIO_PIN_SET);
  SPI2_Restore();
}

static uint8_t LSM303C_Read(GPIO_TypeDef *cs_port, uint16_t cs_pin, uint8_t reg)
{
  uint8_t value;

  SPI2_Stop();
  HAL_GPIO_WritePin(cs_port, cs_pin, GPIO_PIN_RESET);
  SPI2_3W_Write(reg | LSM303C_READ_BIT);
  value = SPI2_3W_Read();
  HAL_GPIO_WritePin(cs_port, cs_pin, GPIO_PIN_SET);
  SPI2_Restore();

  return value;
}

static void LSM303C_WriteReg(uint8_t reg, uint8_t value)
{
  LSM303C_Write(XL_CS_GPIO_Port, XL_CS_Pin, reg, value);
}

static uint8_t LSM303C_ReadReg(uint8_t reg)
{
  return LSM303C_Read(XL_CS_GPIO_Port, XL_CS_Pin, reg);
}

static bool accel_initialized = false;

int Accel_Init(void)
{
  /* Najpierw wlaczenie odczytu po SPI (SIM), dopiero potem WHO_AM_I */
  LSM303C_WriteReg(LSM303C_REG_CTRL_REG4_A, LSM303C_CTRL4_VALUE);

  uint8_t who = LSM303C_ReadReg(LSM303C_REG_WHO_AM_I_A);
  if (who != LSM303C_WHO_AM_I_A_VALUE)
  {
    printf("Accel: nieoczekiwany WHO_AM_I=0x%02X (oczekiwano 0x41)\r\n", who);
    accel_initialized = false;
    return 0;
  }

  LSM303C_WriteReg(LSM303C_REG_CTRL_REG1_A, LSM303C_CTRL1_VALUE);
  accel_initialized = true;
  return 1;
}

static int Accel_ReadDirect(float g[3])
{
  uint8_t b[6];

  if (!accel_initialized && !Accel_Init())
  {
    return 0;
  }

  /* BDU = 1: starszy i mlodszy bajt pochodza zawsze z tej samej probki */
  for (int i = 0; i < 6; i++)
  {
    b[i] = LSM303C_ReadReg((uint8_t)(LSM303C_REG_OUT_X_L_A + i));
  }
  for (int k = 0; k < 3; k++)
  {
    int16_t raw = (int16_t)((b[2 * k + 1] << 8) | b[2 * k]);
    g[k] = raw * LSM303C_SENSITIVITY_2G;
  }
  return 1;
}

int Accel_Read(float g[3])
{
  if (!sampling)
  {
    return Accel_ReadDirect(g);
  }
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    g[k] = s_acc[k];
  }
  Sampling_Unlock();
  return accel_initialized ? 1 : 0;
}


/* ======================= Magnetometr LSM303C ============================ */

static bool mag_initialized = false;

int Mag_Init(void)
{
  /* CTRL_REG3_M: I2C wylaczone, SIM = 1 (odczyt po SPI), tryb ciagly */
  LSM303C_Write(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_CTRL_REG3_M, 0x84);

  uint8_t who = LSM303C_Read(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_WHO_AM_I_M);
  if (who != LSM303C_WHO_AM_I_M_VALUE)
  {
    printf("Mag: nieoczekiwany WHO_AM_I=0x%02X (oczekiwano 0x3D)\r\n", who);
    mag_initialized = false;
    return 0;
  }

  /* CTRL_REG1_M: czujnik temperatury wlaczony, X/Y ultra-high, 10 Hz */
  LSM303C_Write(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_CTRL_REG1_M, 0xF0);
  /* CTRL_REG2_M: zakres +-16 gauss */
  LSM303C_Write(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_CTRL_REG2_M, 0x60);
  /* CTRL_REG4_M: os Z ultra-high */
  LSM303C_Write(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_CTRL_REG4_M, 0x0C);
  /* CTRL_REG5_M: BDU */
  LSM303C_Write(MAG_CS_GPIO_Port, MAG_CS_Pin, LSM303C_REG_CTRL_REG5_M, 0x40);

  mag_initialized = true;
  return 1;
}

static int16_t Mag_Read16(uint8_t reg_l)
{
  uint8_t lo = LSM303C_Read(MAG_CS_GPIO_Port, MAG_CS_Pin, reg_l);
  uint8_t hi = LSM303C_Read(MAG_CS_GPIO_Port, MAG_CS_Pin, (uint8_t)(reg_l + 1));
  return (int16_t)((hi << 8) | lo);
}

static int Mag_ReadDirect(float gauss[3])
{
  if (!mag_initialized && !Mag_Init())
  {
    return 0;
  }
  for (int k = 0; k < 3; k++)
  {
    gauss[k] = Mag_Read16((uint8_t)(LSM303C_REG_OUT_X_L_M + 2 * k)) * LSM303C_MAG_SENSITIVITY;
  }
  return 1;
}

int Mag_Read(float gauss[3])
{
  if (!sampling)
  {
    return Mag_ReadDirect(gauss);
  }
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    gauss[k] = s_mag[k];
  }
  Sampling_Unlock();
  return mag_initialized ? 1 : 0;
}

/* ========================= Temperatury czujnikow ======================== */

static void Temps_ReadRawDirect(int16_t raw[3])
{
  raw[0] = (int8_t)L3GD20_ReadReg(L3GD20_REG_OUT_TEMP);
  uint8_t lo = LSM303C_ReadReg(LSM303C_REG_TEMP_L_A);
  uint8_t hi = LSM303C_ReadReg((uint8_t)(LSM303C_REG_TEMP_L_A + 1));
  raw[1] = (int16_t)((hi << 8) | lo);
  raw[2] = mag_initialized ? Mag_Read16(LSM303C_REG_TEMP_L_M) : 0;
}

void Temps_ReadRaw(int16_t raw[3])
{
  if (!sampling)
  {
    Temps_ReadRawDirect(raw);
    return;
  }
  Sampling_Lock();
  for (int k = 0; k < 3; k++)
  {
    raw[k] = s_temp_raw[k];
  }
  Sampling_Unlock();
}

/* Akcelerometr: 11 bit wyrownane do lewej, 8 LSB/C -> 256 na stopien w 16 bitach;
   magnetometr: 8 LSB/C. Dla obu 0 = 25 C (zgodne z odczytem na plytce ok. 23-28 C). */
void Temps_ReadC(float *accel_c, float *mag_c)
{
  int16_t raw[3];

  Temps_ReadRaw(raw);
  *accel_c = 25.0f + raw[1] / 256.0f;
  *mag_c = 25.0f + raw[2] / 8.0f;
}

/* ========================= Joystick ===================================== */

uint8_t Joy_Read(void)
{
  uint8_t m = 0;

  if (HAL_GPIO_ReadPin(JOY_CENTER_GPIO_Port, JOY_CENTER_Pin) == GPIO_PIN_SET) m |= JOY_MASK_CENTER;
  if (HAL_GPIO_ReadPin(JOY_LEFT_GPIO_Port,   JOY_LEFT_Pin)   == GPIO_PIN_SET) m |= JOY_MASK_LEFT;
  if (HAL_GPIO_ReadPin(JOY_RIGHT_GPIO_Port,  JOY_RIGHT_Pin)  == GPIO_PIN_SET) m |= JOY_MASK_RIGHT;
  if (HAL_GPIO_ReadPin(JOY_UP_GPIO_Port,     JOY_UP_Pin)     == GPIO_PIN_SET) m |= JOY_MASK_UP;
  if (HAL_GPIO_ReadPin(JOY_DOWN_GPIO_Port,   JOY_DOWN_Pin)   == GPIO_PIN_SET) m |= JOY_MASK_DOWN;
  return m;
}

/* ================= Probkowanie czujnikow ================================ */

int Sensors_Start(void)
{
  if (sampling)
  {
    return 1;
  }
  if (!gyro_initialized)
  {
    Gyro_Init();
  }
  if (!accel_initialized)
  {
    Accel_Init();
  }
  if (!mag_initialized)
  {
    Mag_Init();
  }
  s_tick_count = 0;
  Temps_ReadRawDirect(s_temp_raw);
  Gyro_ResetAngle();
  sampling = true;
  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    sampling = false;
    return 0;
  }
  return 1;
}

void Sensors_Stop(void)
{
  HAL_TIM_Base_Stop_IT(&htim6);
  sampling = false;
}

void Sensors_Tick(void)
{
  float rate[3];

  if (!sampling)
  {
    return;
  }

  if (Gyro_ReadRateDirect(rate))
  {
    for (int k = 0; k < 3; k++)
    {
      s_rate[k] = rate[k];
      gyro_angle[k] += rate[k] * SAMPLE_DT;
    }
  }

  if (accel_initialized)
  {
    Accel_ReadDirect(s_acc);
  }

  s_tick_count++;
  if (mag_initialized && (s_tick_count % 10) == 0)   /* 10 Hz = ODR magnetometru */
  {
    Mag_ReadDirect(s_mag);
  }
  if ((s_tick_count % 100) == 0)                     /* temperatury co 1 s */
  {
    Temps_ReadRawDirect(s_temp_raw);
  }
}


/* ========================= Wyswietlacz LCD ============================== */

#define LCD_DIGITS 6

void Lcd_Clear(void)
{
  BSP_LCD_GLASS_Clear();
}

void Lcd_Print(const char *text)
{
  uint8_t buf[LCD_DIGITS + 1];

  strncpy((char *)buf, text, LCD_DIGITS);
  buf[LCD_DIGITS] = 0;

  BSP_LCD_GLASS_Clear();
  BSP_LCD_GLASS_DisplayString(buf);
}

int Lcd_PrintInt(int32_t value)
{
  char buf[16];
  int len = snprintf(buf, sizeof(buf), "%6ld", (long)value);

  if (len > LCD_DIGITS)
  {
    Lcd_Print("OVERFL");
    return 0;
  }
  Lcd_Print(buf);
  return 1;
}

int Lcd_PrintFloat(float value, uint8_t decimals)
{
  static const uint32_t pow10[] = { 1, 10, 100, 1000, 10000 };
  uint16_t out[LCD_DIGITS + 1];
  float a = fabsf(value);
  int d = (decimals > 4) ? 4 : decimals;

  if (isnan(value) || a >= 999999.5f)
  {
    Lcd_Print("OVERFL");
    return 0;
  }

  for (; d >= 0; d--)
  {
    uint32_t n = (uint32_t)(a * pow10[d] + 0.5f);
    int neg = (value < 0.0f && n != 0) ? 1 : 0;

    /* liczba cyfr: co najmniej d + 1 (np. 0.05 -> "005") */
    int digits = 1;
    for (uint32_t t = n; t >= 10; t /= 10)
    {
      digits++;
    }
    if (digits < d + 1)
    {
      digits = d + 1;
    }

    int len = digits + neg;
    if (len > LCD_DIGITS)
    {
      continue;   /* sprobuj z mniejsza liczba miejsc po przecinku */
    }

    /* wyrownanie do prawej, kropka po ostatniej cyfrze czesci calkowitej */
    for (int i = 0; i < LCD_DIGITS; i++)
    {
      out[i] = ' ';
    }
    out[LCD_DIGITS] = 0;

    int pos = LCD_DIGITS - 1;
    for (int i = 0; i < digits; i++, pos--)
    {
      out[pos] = (uint16_t)('0' + (n % 10));
      n /= 10;
      if (d > 0 && i == d)
      {
        out[pos] |= DOT;
      }
    }
    if (neg)
    {
      out[pos] = '-';
    }

    BSP_LCD_GLASS_Clear();
    BSP_LCD_GLASS_DisplayStrDeci(out);
    return 1;
  }

  Lcd_Print("OVERFL");
  return 0;
}
