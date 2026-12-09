/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under Ultimate Liberty license
  * SLA0044, the "License"; You may not use this file except in compliance with
  * the License. You may obtain a copy of the License at:
  *                             www.st.com/SLA0044
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "fatfs.h"
#include "lcd.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "stm32l476g_discovery_glass_lcd.h"
#include "peripherals.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* Przekierowanie printf() na USART2, zgodnie z sr_lab02.pdf (sekcja 6 / 8.5) */
int _write(int file, char *ptr, int len)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, 50);
  return len;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_LCD_Init();
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  MX_SPI1_Init();
  MX_FATFS_Init();
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  BSP_LCD_GLASS_Clear();
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_0);
  HAL_Delay(200);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_1);
  HAL_Delay(200);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_2);
  HAL_Delay(200);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_3);
  HAL_Delay(200);
  BSP_LCD_GLASS_Clear();
  HAL_Delay(200);

  /* Montowanie karty SD. */
  FRESULT fr = f_mount(&USERFatFS, USERPath, 1);
  if (fr != FR_OK)
  {
    printf("SD: f_mount nie powiodlo sie, kod=%d\r\n", fr);
  }
  else
  {
    printf("SD: system plikow zamontowany poprawnie\r\n");
  }

  BSP_LCD_GLASS_DisplayBar(LCD_BAR_0);
  // printf("Gyro: %s\r\n", Gyro_Init() ? "OK" : "BLAD"); /* zyroskop wyciety, patrz SR/backup */

  BSP_LCD_GLASS_DisplayBar(LCD_BAR_1);
  printf("Accel: %s\r\n", Accel_Init() ? "OK" : "BLAD");

  BSP_LCD_GLASS_DisplayBar(LCD_BAR_2);
  printf("Mag: %s\r\n", Mag_Init() ? "OK" : "BLAD");

  BSP_LCD_GLASS_DisplayBar(LCD_BAR_3);
  printf("Probkowanie TIM6: %s\r\n", Sensors_Start() ? "OK" : "BLAD");

  uint32_t demo_tick = HAL_GetTick();
  BSP_LCD_GLASS_Clear();

  uint8_t control = 0;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* Tymczasowy test peryferiow: co 500 ms wypisz odczyty, na LCD kat Z z zyroskopu */
    if (HAL_GetTick() - demo_tick >= 500)
    {
      float rate[3] = { 0 }, ang[3] = { 0 }, acc[3] = { 0 }, mag[3] = { 0 };
      int16_t traw[3];
      float t_acc, t_mag;
      demo_tick = HAL_GetTick();
      // Gyro_ReadRate(rate); /* zyroskop wyciety, patrz SR/backup */
      // Gyro_GetAngle(ang); /* zyroskop wyciety, patrz SR/backup */
      Accel_Read(acc);
      Mag_Read(mag);
      Temps_ReadRaw(traw);
      Temps_ReadC(&t_acc, &t_mag);
      uint8_t joy = Joy_Read();
      printf("G[dps] %6.1f %6.1f %6.1f | kat %6.1f %6.1f %6.1f | A[g] %6.3f %6.3f %6.3f"
             " | M[G] %6.3f %6.3f %6.3f | T akc %.1fC mag %.1fC gyro(raw) %d | joy %c%c%c%c%c\r\n",
             rate[0], rate[1], rate[2], ang[0], ang[1], ang[2],
             acc[0], acc[1], acc[2], mag[0], mag[1], mag[2],
             t_acc, t_mag, traw[0],
             (joy & JOY_MASK_CENTER) ? 'C' : '-', (joy & JOY_MASK_LEFT) ? 'L' : '-',
             (joy & JOY_MASK_RIGHT) ? 'R' : '-', (joy & JOY_MASK_UP) ? 'U' : '-',
             (joy & JOY_MASK_DOWN) ? 'D' : '-');

      if (joy & JOY_MASK_UP) control++;
      if (joy & JOY_MASK_DOWN) control += 2;
      control = control % 3;
      Lcd_PrintFloat(ang[control], 2);
    }
    HAL_Delay(10);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);
  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE|RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 40;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC|RCC_PERIPHCLK_USART2;
  PeriphClkInit.Usart2ClockSelection = RCC_USART2CLKSOURCE_PCLK1;
  PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }
  /** Enable MSI Auto calibration
  */
  HAL_RCCEx_EnableMSIPLLMode();
}

/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    Sensors_Tick();
  }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */

  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     tex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
