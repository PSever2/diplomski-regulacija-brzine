#include "stm32f4xx_hal.h"
#include "pogon.h"

#define PWM_PERIOD 4200      /* TIM1: 84 MHz / 4200 = 20 kHz */
#define SERVO_PERIOD 20000   /* TIM3: 1 MHz, 50 Hz */
#define KUT0_US 500
#define KUT180_US 2500
#define BROJ_PAROVA 512      /* ADC: 512 parova uzoraka = 4.7 ms */

static TIM_HandleTypeDef htim1, htim3;
static ADC_HandleTypeDef hadc1;
static DMA_HandleTypeDef hdma;
static uint16_t adc[2 * BROJ_PAROVA];

/* HSI 16 MHz -> PLL -> 84 MHz */
void takt_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    osc.PLL.PLLM = 16;
    osc.PLL.PLLN = 336;
    osc.PLL.PLLP = RCC_PLLP_DIV4;
    osc.PLL.PLLQ = 7;
    HAL_RCC_OscConfig(&osc);

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2);
}

static void pwm_timer(TIM_HandleTypeDef *htim, TIM_TypeDef *tim, uint32_t psc, uint32_t period)
{
    TIM_OC_InitTypeDef oc = {0};
    htim->Instance = tim;
    htim->Init.Prescaler = psc;
    htim->Init.CounterMode = TIM_COUNTERMODE_UP;
    htim->Init.Period = period - 1;
    htim->Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim->Init.RepetitionCounter = 0;
    htim->Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(htim);
    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = 0;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_1);
    HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(htim, TIM_CHANNEL_1);
}

/* BTS7960: RPWM = PA8, LPWM = PA9, R_EN i L_EN = PB10 */
void motor_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_TIM1_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(GPIOA, &gpio);

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Alternate = 0;
    HAL_GPIO_Init(GPIOB, &gpio);

    pwm_timer(&htim1, TIM1, 0, PWM_PERIOD);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
}

void motor_omoguci(int ukljuceno)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, ukljuceno ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void motor_postavi(float pwm)
{
    if (pwm > 100.0f) pwm = 100.0f;
    if (pwm < -100.0f) pwm = -100.0f;
    uint32_t impuls = (uint32_t)((pwm >= 0 ? pwm : -pwm) * PWM_PERIOD / 100.0f);
    if (pwm >= 0) {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, impuls);
    } else {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, impuls);
    }
}

/* Servo MG90S: PB4, TIM3_CH1 */
void servo_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOB, &gpio);
    pwm_timer(&htim3, TIM3, 83, SERVO_PERIOD);
}

void servo_kut(float kut)
{
    if (kut < 0) kut = 0;
    if (kut > 180) kut = 180;
    int impuls = KUT0_US + (int)(kut * (KUT180_US - KUT0_US) / 180.0f + 0.5f);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, (uint32_t)impuls);
}

/* Struja: R_IS = PA4 (kanal 4), L_IS = PB0 (kanal 8), ADC + DMA kruzno */
void struja_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    ADC_ChannelConfTypeDef kanal = {0};
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();

    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    gpio.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &gpio);

    hdma.Instance = DMA2_Stream0;
    hdma.Init.Channel = DMA_CHANNEL_0;
    hdma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma.Init.MemInc = DMA_MINC_ENABLE;
    hdma.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma.Init.Mode = DMA_CIRCULAR;
    hdma.Init.Priority = DMA_PRIORITY_LOW;
    hdma.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    HAL_DMA_Init(&hdma);
    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma);

    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = ENABLE;
    hadc1.Init.ContinuousConvMode = ENABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 2;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
    HAL_ADC_Init(&hadc1);

    kanal.SamplingTime = ADC_SAMPLETIME_84CYCLES;
    kanal.Channel = ADC_CHANNEL_4;
    kanal.Rank = 1;
    HAL_ADC_ConfigChannel(&hadc1, &kanal);
    kanal.Channel = ADC_CHANNEL_8;
    kanal.Rank = 2;
    HAL_ADC_ConfigChannel(&hadc1, &kanal);
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc, 2 * BROJ_PAROVA);
}

/* Srednja vrijednost oba kanala u zadnjih 4.7 ms, pomnozena sa 16 */
void struja_srednja(uint16_t *r_is, uint16_t *l_is)
{
    uint32_t zr = 0, zl = 0;
    for (int i = 0; i < BROJ_PAROVA; i++) {
        zr += adc[2 * i];
        zl += adc[2 * i + 1];
    }
    *r_is = (uint16_t)(zr / (BROJ_PAROVA / 16));
    *l_is = (uint16_t)(zl / (BROJ_PAROVA / 16));
}
