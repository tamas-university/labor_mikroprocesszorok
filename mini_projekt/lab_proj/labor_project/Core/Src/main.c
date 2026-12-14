/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : RTC + light sensor (TSL2561) + OLED
  *                   Reads the light sensor periodically and shows it on the
  *                   OLED together with the RTC date/time.
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "rtc.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "OLED.h"
#include "light_sensor.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SENSOR_PERIOD_MS   500U   // default integration time is ~402 ms
#define LIGHT_CHANGE_THRESHOLD   50U   // minimum difference in the measured light value (raw counts) that counts as a "change"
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
// I2C bus recovery. If a reset or a flash download interrupted a transfer, the sensor
// can keep SDA low (it has no reset pin, only removing the power resets it).
// Up to 9 clock pulses on SCL until SDA is released, then a STOP.
// It must run before MX_I2C1_Init().
static void I2C_Bus_Recovery(void)
{
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOB_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_SET);
  gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;          // PB6 = SCL, PB7 = SDA, as plain open-drain outputs
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &gpio);
  for (int i = 0; i < 9 && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_7) == GPIO_PIN_RESET; i++)
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    HAL_Delay(1);
  }
  // STOP condition (SDA low -> high while SCL is high): every device goes back to idle
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
  HAL_Delay(1);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
  HAL_Delay(1);
}

// Redraw the whole screen: date, time (big) and the raw light value
//static void Display_Update(const RTC_DateTypeDef *date, const RTC_TimeTypeDef *time, uint16_t light)
//{
//  char line[24];
//
//  OLED_Fill(Black);
//
//  // Line 1: date (the RTC stores the year as 0..99, counted from 2000)
//  snprintf(line, sizeof(line), "20%02u-%02u-%02u", date->Year, date->Month, date->Date);
//  OLED_SetCursor(0, 0);
//  OLED_WriteString(line, Font_7x10, White);
//
//  // Line 2: time, big font (8 characters * 11 px = 88 px)
//  snprintf(line, sizeof(line), "%02u:%02u:%02u", time->Hours, time->Minutes, time->Seconds);
//  OLED_SetCursor(0, 16);
//  OLED_WriteString(line, Font_11x18, White);
//
//  // Line 3: raw channel 0 value (visible + IR), up to 5 digits
//  snprintf(line, sizeof(line), "Light: %u", light);
//  OLED_SetCursor(0, 44);
//  OLED_WriteString(line, Font_7x10, White);
//
//  OLED_UpdateScreen();
//}

static void Display_Update(const RTC_DateTypeDef *date, const RTC_TimeTypeDef *time,
                           uint16_t light, const RTC_TimeTypeDef *change_time, uint8_t change_valid)
{
  char line[24];

  OLED_Fill(Black);

  snprintf(line, sizeof(line), "20%02u-%02u-%02u", date->Year, date->Month, date->Date);
  OLED_SetCursor(0, 0);
  OLED_WriteString(line, Font_7x10, White);

  snprintf(line, sizeof(line), "%02u:%02u:%02u", time->Hours, time->Minutes, time->Seconds);
  OLED_SetCursor(0, 14);
  OLED_WriteString(line, Font_11x18, White);

  snprintf(line, sizeof(line), "Light: %u", light);
  OLED_SetCursor(0, 36);
  OLED_WriteString(line, Font_7x10, White);

  if (change_valid)
  {
    snprintf(line, sizeof(line), "Chg: %02u:%02u:%02u",
             change_time->Hours, change_time->Minutes, change_time->Seconds);
  }
  else
  {
    snprintf(line, sizeof(line), "Chg: --:--:--");   // no change detected yet
  }
  OLED_SetCursor(0, 50);
  OLED_WriteString(line, Font_7x10, White);

  OLED_UpdateScreen();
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
  I2C_Bus_Recovery();
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
  RTC_TimeTypeDef change_time = {0};   // time of the last 10+ change
  uint8_t change_valid = 0;
  uint16_t light_ref = 0;              // light value at the last recorded change
  uint8_t light_ref_valid = 0;

  OLED_Init();
  Light_Sensor_Power_On(MEMORY_MODE);
  HAL_Delay(450);                       // wait for the first integration cycle to finish

  RTC_TimeTypeDef rtc_time = {0};
  RTC_DateTypeDef rtc_date = {0};
  uint16_t light_value = 0;
  uint8_t last_second = 0xFF;           // impossible value -> forces the first redraw
  uint32_t last_sensor_tick = HAL_GetTick() - SENSOR_PERIOD_MS;   // read the sensor right away
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	    uint8_t redraw = 0;

	    // Read the RTC first (GetTime, then GetDate)
	    HAL_RTC_GetTime(&hrtc, &rtc_time, RTC_FORMAT_BIN);
	    HAL_RTC_GetDate(&hrtc, &rtc_date, RTC_FORMAT_BIN);

	    // Periodic sensor read
	    if ((HAL_GetTick() - last_sensor_tick) >= SENSOR_PERIOD_MS)
	    {
	      last_sensor_tick += SENSOR_PERIOD_MS;
	      light_value = Light_Sensor_Read_Value(MEMORY_MODE);
	      redraw = 1;

	      if (!light_ref_valid)
	      {
	        light_ref = light_value;          // first reading = starting reference
	        light_ref_valid = 1;
	      }
	      else
	      {
	        uint16_t diff = (light_value > light_ref) ? (light_value - light_ref)
	                                                  : (light_ref - light_value);
	        if (diff >= LIGHT_CHANGE_THRESHOLD)
	        {
	          change_time = rtc_time;         // remember when it happened
	          change_valid = 1;
	          light_ref = light_value;        // measure the next change from here
	        }
	      }
	    }

	    if (rtc_time.Seconds != last_second)
	    {
	      last_second = rtc_time.Seconds;
	      redraw = 1;
	    }

	    if (redraw)
	    {
	      Display_Update(&rtc_date, &rtc_time, light_value, &change_time, change_valid);
	    }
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE|RCC_OSCILLATORTYPE_LSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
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
  /* If something fails (LSE crystal, I2C sensor, ...): all 4 LEDs blink together */
  __disable_irq();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  GPIO_InitTypeDef gpio = {0};
  gpio.Pin = HMI_LED_1_Pin | HMI_LED_2_Pin | HMI_LED_3_Pin | HMI_LED_4_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  HAL_GPIO_Init(GPIOD, &gpio);
  while (1)
  {
    HAL_GPIO_TogglePin(GPIOD, gpio.Pin);
    for (volatile uint32_t i = 0; i < 3000000; i++);   // approx. 0.2 s (HAL_Delay does not work with interrupts disabled)
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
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
	 ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
