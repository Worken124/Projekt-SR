#include "peripherals.h"
#include "spi.h"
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
