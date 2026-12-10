#include "peripherals.h"
#include "spi.h"
#include "stm32l476g_discovery_glass_lcd.h"
#include <stdio.h>
#include <stdbool.h>

/* ===================== Zyroskop ========================== */

#define L3GD20_REG_WHO_AM_I     0x0F
#define L3GD20_REG_CTRL_REG1    0x20
#define L3GD20_REG_CTRL_REG4    0x23
#define L3GD20_REG_OUT_X_L      0x28

#define L3GD20_WHO_AM_I_VALUE   0xD4
#define L3GD20_H_WHO_AM_I_VALUE 0xD7

#define L3GD20_READ_BIT         0x80
#define L3GD20_AUTOINCR_BIT     0x40

#define L3GD20_SENSITIVITY_250DPS 0.00875f

static bool gyro_initialized = false;

static float gyro_angle_x = 0.0f;
static float gyro_angle_y = 0.0f;
static float gyro_angle_z = 0.0f;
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

static void L3GD20_ReadXYZRaw(int16_t raw[3])
{
	uint8_t tx[7] = { 0 };
	uint8_t rx[7] = { 0 };

	tx[0] = L3GD20_REG_OUT_X_L | L3GD20_READ_BIT | L3GD20_AUTOINCR_BIT;

	L3GD20_CS(GPIO_PIN_RESET);
	HAL_SPI_TransmitReceive(&hspi2, tx, rx, 7, HAL_MAX_DELAY);
	L3GD20_CS(GPIO_PIN_SET);

	raw[0] = (int16_t)((rx[2] << 8) | rx[1]); /* X */
	raw[1] = (int16_t)((rx[4] << 8) | rx[3]); /* Y */
	raw[2] = (int16_t)((rx[6] << 8) | rx[5]); /* Z */
}

static void L3GD20_Init(void)
{
	uint8_t who = L3GD20_ReadReg(L3GD20_REG_WHO_AM_I);

	if (who != L3GD20_WHO_AM_I_VALUE && who != L3GD20_H_WHO_AM_I_VALUE)
	{
		printf("Gyro: nieoczekiwany WHO_AM_I=0x%02X (oczekiwano 0xD4/0xD7)\r\n", who);
	}

	L3GD20_WriteReg(L3GD20_REG_CTRL_REG1, 0x0F);
	L3GD20_WriteReg(L3GD20_REG_CTRL_REG4, 0x00);

	gyro_initialized = true;

	gyro_angle_x = 0.0f;
	gyro_angle_y = 0.0f;
	gyro_angle_z = 0.0f;
	gyro_last_tick = HAL_GetTick();
}

void Gyro_ReadAndDisplay(void)
{
	int16_t raw[3];
	float x, y, z;
	uint32_t now_tick;
	float dt;

	if (!gyro_initialized)
	{
		L3GD20_Init();
	}

	L3GD20_ReadXYZRaw(raw);

	x = raw[0] * L3GD20_SENSITIVITY_250DPS;
	y = raw[1] * L3GD20_SENSITIVITY_250DPS;
	z = raw[2] * L3GD20_SENSITIVITY_250DPS;

	now_tick = HAL_GetTick();
	dt = (now_tick - gyro_last_tick) / 1000.0f;
	gyro_last_tick = now_tick;

	gyro_angle_x += x * dt;
	gyro_angle_y += y * dt;
	gyro_angle_z += z * dt;

	//printf("Gyro X=%.2f Y=%.2f Z=%.2f dps | Angle X=%.2f Y=%.2f Z=%.2f deg\r\n", x, y, z, gyro_angle_x, gyro_angle_y, gyro_angle_z);
}

/* ===================== Akcelerometr ========================== */

#define LSM303C_A_REG_WHO_AM_I   0x0F
#define LSM303C_A_REG_CTRL_REG1  0x20
#define LSM303C_A_REG_CTRL_REG4  0x23
#define LSM303C_A_REG_OUT_X_L    0x28

#define LSM303C_A_WHO_AM_I_VALUE 0x41

#define LSM303C_A_READ_BIT       0x80

#define LSM303C_A_CTRL4_VALUE    0x07
#define LSM303C_A_CTRL1_VALUE    0x3F

#define LSM303C_A_SENSITIVITY_2G 0.000061f

static bool accel_initialized = false;

static float accel_x = 0.0f;
static float accel_y = 0.0f;
static float accel_z = 0.0f;

static void LSM303C_A_CS(GPIO_PinState state)
{
	HAL_GPIO_WritePin(XL_CS_GPIO_Port, XL_CS_Pin, state);
}

static void LSM303C_A_SPI_1Line(void)
{
	hspi2.Init.Direction = SPI_DIRECTION_1LINE;
	HAL_SPI_Init(&hspi2);
}

static void LSM303C_A_SPI_2Lines(void)
{
	hspi2.Init.Direction = SPI_DIRECTION_2LINES;
	HAL_SPI_Init(&hspi2);
}

static void LSM303C_A_WriteReg(uint8_t reg, uint8_t value)
{
	uint8_t tx[2] = { (uint8_t)(reg & 0x7F), value };

	LSM303C_A_CS(GPIO_PIN_RESET);
	HAL_SPI_Transmit(&hspi2, tx, 2, HAL_MAX_DELAY);
	LSM303C_A_CS(GPIO_PIN_SET);
}

static void LSM303C_A_ReadRegs(uint8_t reg, uint8_t *buf, uint16_t len)
{
	uint8_t addr = (uint8_t)(reg | LSM303C_A_READ_BIT);

	LSM303C_A_CS(GPIO_PIN_RESET);
	HAL_SPI_Transmit(&hspi2, &addr, 1, HAL_MAX_DELAY);
	HAL_SPI_Receive(&hspi2, buf, len, HAL_MAX_DELAY);
	LSM303C_A_CS(GPIO_PIN_SET);
}

static uint8_t LSM303C_A_ReadReg(uint8_t reg)
{
	uint8_t value = 0;

	LSM303C_A_ReadRegs(reg, &value, 1);

	return value;
}

static void LSM303C_A_ReadXYZRaw(int16_t raw[3])
{
	uint8_t rx[6] = { 0 };

	LSM303C_A_ReadRegs(LSM303C_A_REG_OUT_X_L, rx, 6);

	raw[0] = (int16_t)((rx[1] << 8) | rx[0]); /* X */
	raw[1] = (int16_t)((rx[3] << 8) | rx[2]); /* Y */
	raw[2] = (int16_t)((rx[5] << 8) | rx[4]); /* Z */
}

static void LSM303C_A_Init(void)
{
	uint8_t who;

	LSM303C_A_WriteReg(LSM303C_A_REG_CTRL_REG4, LSM303C_A_CTRL4_VALUE);

	who = LSM303C_A_ReadReg(LSM303C_A_REG_WHO_AM_I);

	if (who != LSM303C_A_WHO_AM_I_VALUE)
	{
		printf("Accel: nieoczekiwany WHO_AM_I=0x%02X (oczekiwano 0x41)\r\n", who);
	}

	LSM303C_A_WriteReg(LSM303C_A_REG_CTRL_REG1, LSM303C_A_CTRL1_VALUE);

	accel_initialized = true;
}

void Accel_ReadAndDisplay(void)
{
	int16_t raw[3];

	LSM303C_A_SPI_1Line();

	if (!accel_initialized)
	{
		LSM303C_A_Init();
	}

	LSM303C_A_ReadXYZRaw(raw);

	LSM303C_A_SPI_2Lines();

	accel_x = raw[0] * LSM303C_A_SENSITIVITY_2G;
	accel_y = raw[1] * LSM303C_A_SENSITIVITY_2G;
	accel_z = raw[2] * LSM303C_A_SENSITIVITY_2G;

	//printf("Accel X=%.3f Y=%.3f Z=%.3f g\r\n", accel_x, accel_y, accel_z);
}

/* ========================= Wyswietlacz LCD ============================== */

#define LCD_DIGITS 6

static void Lcd_ShowRightAligned(const uint16_t *chars, uint8_t len)
{
	uint16_t buf[LCD_DIGITS + 1];
	uint8_t pad = LCD_DIGITS - len;
	uint8_t i;

	for (i = 0; i < pad; i++)
	{
		buf[i] = ' ';
	}
	for (i = 0; i < len; i++)
	{
		buf[pad + i] = chars[i];
	}
	buf[LCD_DIGITS] = 0;

	BSP_LCD_GLASS_DisplayStrDeci(buf);
}

static uint8_t Lcd_FormatNumber(uint32_t magnitude, bool negative, uint8_t decimals, uint16_t out[LCD_DIGITS])
{
	char digits[11];
	uint8_t n = 0;
	uint8_t len = 0;
	uint8_t i;

	do
	{
		digits[n++] = (char)('0' + magnitude % 10);
		magnitude /= 10;
	} while (magnitude != 0 || n <= decimals);

	if (n + (negative ? 1 : 0) > LCD_DIGITS) // Konieczne do asercji
	{
		return 0;
	}

	if (negative)
	{
		out[len++] = '-';
	}
	for (i = n; i > 0; i--)
	{
		out[len] = (uint16_t)digits[i - 1];
		if (decimals > 0 && (i - 1) == decimals)
		{
			out[len] |= DOT;
		}
		len++;
	}

	return len;
}

static void Lcd_ShowError(void)
{
	static const uint16_t err[] = { 'E', 'R', 'R' };

	Lcd_ShowRightAligned(err, 3);
}

void Lcd_DisplayText(const char *text)
{
	uint16_t buf[LCD_DIGITS + 1];
	uint8_t i;

	for (i = 0; i < LCD_DIGITS; i++)
	{
		if (text != NULL && *text != '\0')
		{
			buf[i] = (uint8_t)*text++;
		}
		else
		{
			buf[i] = ' '; // zeby nie trzeba było czyscic
		}
	}
	buf[LCD_DIGITS] = 0;

	BSP_LCD_GLASS_DisplayStrDeci(buf);
}

void Lcd_DisplayInt(int value)
{
	uint16_t buf[LCD_DIGITS];
	uint32_t magnitude;
	uint8_t len;

	magnitude = (value < 0) ? (uint32_t)(-(int64_t)value) : (uint32_t)value;

	len = Lcd_FormatNumber(magnitude, value < 0, 0, buf);
	if (len == 0)
	{
		Lcd_ShowError(); // poza zakresem -99999 .. 999999
		return;
	}

	Lcd_ShowRightAligned(buf, len);
}

void Lcd_DisplayFloat(float value, uint8_t decimals)
{
	static const float pow10[] = { 1.0f, 10.0f, 100.0f, 1000.0f, 10000.0f, 100000.0f };
	uint16_t buf[LCD_DIGITS];
	bool negative;
	float abs_value;
	uint32_t scaled;
	uint8_t len = 0;
	int8_t d;

	if (value != value) /* NaN */
	{
		Lcd_ShowError();
		return;
	}

	negative = (value < 0.0f);
	abs_value = negative ? -value : value;

	if (decimals > LCD_DIGITS - 1) // Ogranicznik precyzji do max 5 liczb po przecinku
	{
		decimals = LCD_DIGITS - 1;
	}

	for (d = (int8_t)decimals; d >= 0; d--)
	{
		float f = abs_value * pow10[d] + 0.5f; // zaokraglenie

		if (f >= 1000000.0f)
		{
			continue;
		}
		scaled = (uint32_t)f;

		len = Lcd_FormatNumber(scaled, negative && scaled != 0, (uint8_t)d, buf); // negative && scaled != 0 by nie było -0.0
		if (len != 0)
		{
			break;
		}
	}

	if (len == 0)
	{
		Lcd_ShowError();
		return;
	}

	Lcd_ShowRightAligned(buf, len);
}

/* ========================= Joystick ===================================== */

int Joy_Up(void)
{
	return HAL_GPIO_ReadPin(JOY_UP_GPIO_Port, JOY_UP_Pin) == GPIO_PIN_SET;
}

int Joy_Down(void)
{
	return HAL_GPIO_ReadPin(JOY_DOWN_GPIO_Port, JOY_DOWN_Pin) == GPIO_PIN_SET;
}

int Joy_Right(void)
{
	return HAL_GPIO_ReadPin(JOY_RIGHT_GPIO_Port, JOY_RIGHT_Pin) == GPIO_PIN_SET;
}
