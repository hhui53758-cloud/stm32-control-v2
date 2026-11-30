/* USER CODE BEGIN Header */
/*
 * 当前实验：SW2 按一次暂停或恢复 LED2 闪烁，R9 调节闪烁速度。
 * PA0 按下为低电平，PA1 采样旋钮电压，PB0 输出低电平时 LED2 点亮。
 * OLED 显示旋钮原始读数、LED 翻转间隔、运行状态和采样历史曲线。
 * 应用代码放在对应的 USER CODE BEGIN / END 区域内。
 * 这些英文标记供 CubeMX 保留手写代码使用，不要删除、改名或随意移动。
 */
/* USER CODE END Header */

#include "main.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>

/* USER CODE END Includes */

/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* USER CODE BEGIN PD */
enum
{
  BUTTON_DEBOUNCE_MS = 25,
  KNOB_UPDATE_MS = 20,
  ADC_CALIBRATION_TIMEOUT_MS = 10,
  ADC_MAX_CODE = 4095,
  BLINK_MIN_MS = 100,
  BLINK_MAX_MS = 1000,
  OLED_UPDATE_MS = 100,
  OLED_SPI_TIMEOUT_MS = 20,
  OLED_WIDTH = 128,
  OLED_PAGES = 8,
  OLED_GRAPH_TOP = 16,
  OLED_GRAPH_BOTTOM = OLED_PAGES * 8 - 1,
  OLED_HISTORY_SAMPLES = OLED_WIDTH - 2
};

#define OLED_CS_PIN GPIO_PIN_4
#define OLED_DC_PIN GPIO_PIN_6
#define OLED_RESET_PIN GPIO_PIN_2

/* USER CODE END PD */

/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* USER CODE BEGIN PV */

/* USER CODE END PV */

void SystemClock_Config(void);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
static HAL_StatusTypeDef OLED_WaitSpi(uint32_t flag, uint32_t expected)
{
  const uint32_t started_at = HAL_GetTick();
  while ((SPI1->SR & flag) != expected)
  {
    if (HAL_GetTick() - started_at >= OLED_SPI_TIMEOUT_MS)
    {
      return HAL_TIMEOUT;
    }
  }
  return HAL_OK;
}

static HAL_StatusTypeDef OLED_Write(GPIO_PinState dc, const uint8_t *bytes,
                                   uint16_t count)
{
  HAL_GPIO_WritePin(GPIOA, OLED_DC_PIN, dc);
  HAL_GPIO_WritePin(GPIOA, OLED_CS_PIN, GPIO_PIN_RESET);
  HAL_StatusTypeDef result = HAL_OK;

  for (uint16_t index = 0; index < count; ++index)
  {
    result = OLED_WaitSpi(SPI_SR_TXE, SPI_SR_TXE);
    if (result != HAL_OK)
    {
      break;
    }
    SPI1->DR = bytes[index];
  }
  if (result == HAL_OK)
  {
    result = OLED_WaitSpi(SPI_SR_TXE, SPI_SR_TXE);
  }
  if (result == HAL_OK)
  {
    result = OLED_WaitSpi(SPI_SR_BSY, 0U);
  }

  HAL_GPIO_WritePin(GPIOA, OLED_CS_PIN, GPIO_PIN_SET);
  return result;
}

static HAL_StatusTypeDef OLED_Init(void)
{
  GPIO_InitTypeDef pins = {0};
  HAL_GPIO_WritePin(GPIOA, OLED_CS_PIN | OLED_RESET_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOA, OLED_DC_PIN, GPIO_PIN_RESET);
  pins.Pin = OLED_CS_PIN | OLED_DC_PIN | OLED_RESET_PIN;
  pins.Mode = GPIO_MODE_OUTPUT_PP;
  pins.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &pins);

  pins.Pin = GPIO_PIN_5 | GPIO_PIN_7;
  pins.Mode = GPIO_MODE_AF_PP;
  HAL_GPIO_Init(GPIOA, &pins);

  __HAL_RCC_SPI1_CLK_ENABLE();
  __HAL_RCC_SPI1_FORCE_RESET();
  __HAL_RCC_SPI1_RELEASE_RESET();
  /* SPI 模式 0，最高位先发，8 MHz 除以 8，单线发送。 */
  SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_BR_1 |
              SPI_CR1_BIDIMODE | SPI_CR1_BIDIOE;
  SET_BIT(SPI1->CR1, SPI_CR1_SPE);

  HAL_Delay(20);
  HAL_GPIO_WritePin(GPIOA, OLED_RESET_PIN, GPIO_PIN_RESET);
  HAL_Delay(5);
  HAL_GPIO_WritePin(GPIOA, OLED_RESET_PIN, GPIO_PIN_SET);
  HAL_Delay(20);

  /* 按 SSD1306、128×64、板载升压电路配置。 */
  static const uint8_t init[] = {
    0xAE,                   /* 先关显示 */
    0xD5, 0x80,             /* 显示时钟 */
    0xA8, 0x3F, 0xD3, 0x00, /* 64 行、无偏移 */
    0x40, 0xA1, 0xC8,       /* 起始行及扫描方向 */
    0xDA, 0x12,             /* 行引脚配置 */
    0x81, 0x40,             /* 对比度 */
    0xD9, 0xF1, 0xDB, 0x40, /* 预充电及公共端电压 */
    0x8D, 0x14,             /* 启用片内升压 */
    0x20, 0x00,             /* 水平寻址 */
    0xA4, 0xA6, 0x2E, 0xAF  /* 按显存显示、正常极性、停止滚动、开显示 */
  };
  return OLED_Write(GPIO_PIN_RESET, init, sizeof(init));
}

static void OLED_DrawText(uint8_t *page, const char *text)
{
  /* 每个字形占 5 列，每列的 7 个低位对应从上到下的像素。 */
  static const char characters[] = " 0123456789ACDEMNPRSTU";
  static const uint8_t glyphs[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, /* 空格 */
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, /* 0 */
    {0x00, 0x42, 0x7F, 0x40, 0x00}, /* 1 */
    {0x42, 0x61, 0x51, 0x49, 0x46}, /* 2 */
    {0x21, 0x41, 0x45, 0x4B, 0x31}, /* 3 */
    {0x18, 0x14, 0x12, 0x7F, 0x10}, /* 4 */
    {0x27, 0x45, 0x45, 0x45, 0x39}, /* 5 */
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, /* 6 */
    {0x01, 0x71, 0x09, 0x05, 0x03}, /* 7 */
    {0x36, 0x49, 0x49, 0x49, 0x36}, /* 8 */
    {0x06, 0x49, 0x49, 0x29, 0x1E}, /* 9 */
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, /* A */
    {0x3E, 0x41, 0x41, 0x41, 0x22}, /* C */
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, /* D */
    {0x7F, 0x49, 0x49, 0x49, 0x41}, /* E */
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, /* M */
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, /* N */
    {0x7F, 0x09, 0x09, 0x09, 0x06}, /* P */
    {0x7F, 0x09, 0x19, 0x29, 0x46}, /* R */
    {0x46, 0x49, 0x49, 0x49, 0x31}, /* S */
    {0x01, 0x01, 0x7F, 0x01, 0x01}, /* T */
    {0x3F, 0x40, 0x40, 0x40, 0x3F}  /* U */
  };

  for (uint16_t x = 0; *text != '\0' && x + 5U < OLED_WIDTH; x += 6U, ++text)
  {
    const char *glyph = strchr(characters, *text);
    if (glyph != NULL)
    {
      memcpy(&page[x], glyphs[glyph - characters], sizeof(glyphs[0]));
    }
  }
}

static void OLED_PlotKnobHistory(uint8_t frame[OLED_PAGES][OLED_WIDTH], uint16_t sample)
{
  static uint16_t history[OLED_HISTORY_SAMPLES];
  static uint16_t next_sample;
  static uint16_t sample_count;

  history[next_sample] = sample;
  next_sample = (next_sample + 1U) % OLED_HISTORY_SAMPLES;
  if (sample_count < OLED_HISTORY_SAMPLES)
  {
    ++sample_count;
  }

  /* 两条水平线标出 ADC 的满量程和零点。 */
  memset(frame[OLED_GRAPH_TOP / 8U], 1U << (OLED_GRAPH_TOP % 8U), OLED_WIDTH);
  memset(frame[OLED_GRAPH_BOTTOM / 8U], 1U << (OLED_GRAPH_BOTTOM % 8U), OLED_WIDTH);

  /* 从最旧的点开始画，最新的点始终在右端。 */
  const uint16_t oldest = (next_sample + OLED_HISTORY_SAMPLES - sample_count) %
                          OLED_HISTORY_SAMPLES;
  const uint16_t first_x = OLED_WIDTH - 1U - sample_count;
  uint16_t previous_y = 0U;
  for (uint16_t i = 0; i < sample_count; ++i)
  {
    const uint16_t reading = history[(oldest + i) % OLED_HISTORY_SAMPLES];
    const uint16_t y = OLED_GRAPH_BOTTOM - 1U -
                       (uint32_t)reading * (OLED_GRAPH_BOTTOM - OLED_GRAPH_TOP - 2U) /
                       ADC_MAX_CODE;
    if (i == 0U)
    {
      previous_y = y;
    }
    const uint16_t top = y < previous_y ? y : previous_y;
    const uint16_t bottom = y > previous_y ? y : previous_y;
    for (uint16_t pixel_y = top; pixel_y <= bottom; ++pixel_y)
    {
      frame[pixel_y / 8U][first_x + i] |= (uint8_t)(1U << (pixel_y % 8U));
    }
    previous_y = y;
  }
}

static void OLED_ShowDashboard(uint16_t knob_raw, uint32_t blink_interval_ms,
                               uint8_t blink_enabled)
{
  static uint8_t frame[OLED_PAGES][OLED_WIDTH];
  static const uint8_t full_screen[] = {0x21, 0, OLED_WIDTH - 1, 0x22, 0, OLED_PAGES - 1};
  char text[24];

  memset(frame, 0, sizeof(frame));
  (void)snprintf(text, sizeof(text), "ADC %4u %s", (unsigned int)knob_raw,
                 blink_enabled ? "RUN" : "PAUSE");
  OLED_DrawText(frame[0], text);
  (void)snprintf(text, sizeof(text), "STEP %lu MS", (unsigned long)blink_interval_ms);
  OLED_DrawText(frame[1], text);
  OLED_PlotKnobHistory(frame, knob_raw);

  if (OLED_Write(GPIO_PIN_RESET, full_screen, sizeof(full_screen)) == HAL_OK)
  {
    (void)OLED_Write(GPIO_PIN_SET, (const uint8_t *)frame, sizeof(frame));
  }
}

static void Knob_ADC_Init(void)
{
  GPIO_InitTypeDef knob_pin = {0};
  knob_pin.Pin = GPIO_PIN_1;
  knob_pin.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOA, &knob_pin);

  /* PCLK2 为 8 MHz，分频后 ADC 时钟为 4 MHz。 */
  __HAL_RCC_ADC_CONFIG(RCC_ADCPCLK2_DIV2);
  __HAL_RCC_ADC1_CLK_ENABLE();
  __HAL_RCC_ADC1_FORCE_RESET();
  __HAL_RCC_ADC1_RELEASE_RESET();

  /* PA1 对应 ADC1 通道 1，单通道序列，采样时间 239.5 周期。 */
  ADC1->SMPR2 = ADC_SMPR2_SMP1;
  ADC1->SQR3 = 1U;
  ADC1->CR2 = ADC_CR2_ADON;
  HAL_Delay(1);

  SET_BIT(ADC1->CR2, ADC_CR2_RSTCAL);
  uint32_t started_at = HAL_GetTick();
  while ((ADC1->CR2 & ADC_CR2_RSTCAL) != 0U)
  {
    if (HAL_GetTick() - started_at >= ADC_CALIBRATION_TIMEOUT_MS)
    {
      Error_Handler();
    }
  }

  SET_BIT(ADC1->CR2, ADC_CR2_CAL);
  started_at = HAL_GetTick();
  while ((ADC1->CR2 & ADC_CR2_CAL) != 0U)
  {
    if (HAL_GetTick() - started_at >= ADC_CALIBRATION_TIMEOUT_MS)
    {
      Error_Handler();
    }
  }

  /* 软件触发连续转换。主循环只在结果就绪时读取。 */
  SET_BIT(ADC1->CR2, ADC_CR2_CONT | ADC_CR2_EXTTRIG | ADC_CR2_EXTSEL);
  SET_BIT(ADC1->CR2, ADC_CR2_SWSTART);
}

/* USER CODE END 0 */

int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* 初始化 HAL（硬件抽象层）及默认的系统毫秒计时基础。 */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* 配置系统时钟：当前使用内部 HSI 8 MHz，未启用 PLL 倍频。 */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* 配置 PA0 按键输入、PB0 灯输出；此函数只在进入循环前执行一次。 */
  MX_GPIO_Init();

  /* USER CODE BEGIN 2 */
  const uint8_t oled_ready = OLED_Init() == HAL_OK;
  Knob_ADC_Init();

  GPIO_PinState last_button_sample = GPIO_PIN_SET;
  GPIO_PinState stable_button = GPIO_PIN_SET;
  uint8_t blink_enabled = 1U;
  uint16_t knob_raw = 0U;
  uint32_t blink_interval_ms = BLINK_MIN_MS;
  uint32_t button_changed_at = HAL_GetTick();
  uint32_t knob_read_at = button_changed_at;
  uint32_t led_changed_at = button_changed_at;
  uint32_t oled_updated_at = button_changed_at;
  HAL_GPIO_WritePin(LED_STATUS_N_GPIO_Port, LED_STATUS_N_Pin, GPIO_PIN_RESET);
  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    const uint32_t now = HAL_GetTick();
    const GPIO_PinState button_sample = HAL_GPIO_ReadPin(KEY_USER_N_GPIO_Port,
                                                        KEY_USER_N_Pin);
    if (button_sample != last_button_sample)
    {
      last_button_sample = button_sample;
      button_changed_at = now;
    }

    /* 连续稳定 25 ms 才接受变化，只在按下时切换一次。 */
    if (button_sample != stable_button && now - button_changed_at >= BUTTON_DEBOUNCE_MS)
    {
      stable_button = button_sample;
      if (stable_button == GPIO_PIN_RESET)
      {
        blink_enabled = !blink_enabled;
        led_changed_at = now;
        HAL_GPIO_WritePin(LED_STATUS_N_GPIO_Port, LED_STATUS_N_Pin,
                          blink_enabled ? GPIO_PIN_RESET : GPIO_PIN_SET);
      }
    }

    if (now - knob_read_at >= KNOB_UPDATE_MS && (ADC1->SR & ADC_SR_EOC) != 0U)
    {
      knob_read_at = now;
      knob_raw = (uint16_t)ADC1->DR;
      blink_interval_ms = BLINK_MIN_MS +
                          (uint32_t)knob_raw * (BLINK_MAX_MS - BLINK_MIN_MS) / ADC_MAX_CODE;
    }

    /* 只在到期时翻转输出，等待期间继续扫描按键和读取旋钮。 */
    if (blink_enabled && now - led_changed_at >= blink_interval_ms)
    {
      led_changed_at = now;
      HAL_GPIO_TogglePin(LED_STATUS_N_GPIO_Port, LED_STATUS_N_Pin);
    }

    if (oled_ready && now - oled_updated_at >= OLED_UPDATE_MS)
    {
      oled_updated_at = now;
      OLED_ShowDashboard(knob_raw, blink_interval_ms, blink_enabled);
    }
  }
  /* USER CODE END 3 */
}

/* CubeMX 生成的时钟配置；后续改时钟优先回到配置界面操作。 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* 初始化异常时关闭可屏蔽中断并停在此处；不会进入正常闪灯流程。 */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT

void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* 启用完整参数断言后，可在此记录出错文件和行号；当前未添加处理逻辑。 */
  /* USER CODE END 6 */
}
#endif
