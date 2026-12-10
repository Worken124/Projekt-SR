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
#include "dma.h"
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
#include "SDHandle.h"
#include "parser.h"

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

#define UART_TX_BUF_SIZE 2048
static uint8_t tx_buf[UART_TX_BUF_SIZE];
static volatile uint16_t tx_head = 0;
static volatile uint16_t tx_tail = 0;
static volatile uint16_t tx_dma_len = 0;

static void uart_tx_kick(void)
{
  if (tx_dma_len != 0 || tx_head == tx_tail) return;
  uint16_t len = (tx_head > tx_tail) ? (tx_head - tx_tail) : (UART_TX_BUF_SIZE - tx_tail);
  tx_dma_len = len;
  if (HAL_UART_Transmit_DMA(&huart2, &tx_buf[tx_tail], len) != HAL_OK)
    tx_dma_len = 0;
}

int _write(int file, char *ptr, int len)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  for (int i = 0; i < len; i++) {
    uint16_t next = (tx_head + 1) & (UART_TX_BUF_SIZE - 1);
    if (next == tx_tail) break;           /* bufor pelny, nie wczytuje więcej */
    tx_buf[tx_head] = (uint8_t)ptr[i];
    tx_head = next;
  }
  uart_tx_kick();
  __set_PRIMASK(primask);
  return len;
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2) {
    tx_tail = (tx_tail + tx_dma_len) & (UART_TX_BUF_SIZE - 1);
    tx_dma_len = 0;
    uart_tx_kick();
  }
}



void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    static uint32_t call_div = 0;

    if (++call_div >= 50)
    {
      call_div = 0;
      Accel_ReadAndDisplay();
      Gyro_ReadAndDisplay();
    }
  }
}

void all_files(void)
{
  char name[32];
  int count = SDHandle_FileCount();

  printf("SD: liczba plikow=%d\r\n", count);
  for (int i = 0; i < count; i++)
  {
    if (SDHandle_FileNameAt(i, name, sizeof(name)))
    {
      printf("SD: plik %d: %s\r\n", i, name);
    }
  }
}

void file_interface(void)
{
  char name[32];
  int file_count = SDHandle_FileCount();
  uint8_t selected_file_indx = 0;
  int joy_up_prev = 0, joy_down_prev = 0, joy_right_prev = 0;

  if (file_count > 0 && SDHandle_FileNameAt(selected_file_indx, name, sizeof(name)))
  {
    printf("SD: zaznaczony plik %d: %s\r\n", selected_file_indx, name);
  }

  while (1)
  {
    int joy_up = Joy_Up();
    int joy_down = Joy_Down();
    int joy_right = Joy_Right();

    if (joy_up && !joy_up_prev && file_count > 0)
    {
      selected_file_indx = (selected_file_indx == 0) ? (file_count - 1) : (selected_file_indx - 1);
      if (SDHandle_FileNameAt(selected_file_indx, name, sizeof(name)))
      {
        printf("SD: zaznaczony plik %d: %s\r\n", selected_file_indx, name);
      }
    }
    else if (joy_down && !joy_down_prev && file_count > 0)
    {
      selected_file_indx = (selected_file_indx + 1) % file_count;
      if (SDHandle_FileNameAt(selected_file_indx, name, sizeof(name)))
      {
        printf("SD: zaznaczony plik %d: %s\r\n", selected_file_indx, name);
      }
    }
    else if (joy_right && !joy_right_prev)
    {
      printf("wybrano %d\r\n", selected_file_indx);
      //SDHandle_PrintFile(selected_file_indx);

      char name[32];
      FIL fil;

      if (!SDHandle_FileNameAt(selected_file_indx, name, sizeof(name)))
      {
    	printf("Nie znaleziono pliku\n");
      }
      Parser_Run(name);


    }

    joy_up_prev = joy_up;
    joy_down_prev = joy_down;
    joy_right_prev = joy_right;

    HAL_Delay(10);
  }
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
  MX_DMA_Init();
  MX_LCD_Init();
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  MX_SPI1_Init();
  MX_FATFS_Init();
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  BSP_LCD_GLASS_Clear();
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_0);
  HAL_Delay(1000);
  Lcd_DisplayFloat(123.456f, 2);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_1);
  HAL_Delay(1000);
  Lcd_DisplayFloat(123.456f, 3);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_2);
  HAL_Delay(1000);
  Lcd_DisplayFloat(-123.456f, 1);
  BSP_LCD_GLASS_DisplayBar(LCD_BAR_3);
  HAL_Delay(1000);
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
    all_files();
  }

  HAL_TIM_Base_Start_IT(&htim6);
  file_interface();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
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
