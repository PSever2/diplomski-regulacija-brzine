#include "stm32f4xx_hal.h"
#include "pogon.h"
#include <math.h>

/* TIM2 broji impulse enkodera (x4), a EXTI na istim pinovima PA0 i PA1 pamti trenutak
   svakog brida brojacem ciklusa DWT (84 MHz). Brzina M/T metodom: broj impulsa podijeljen
   s vremenom izmedu bridova. Mjeri se izmedu bridova iste vrste (pozicija djeljiva s 4),
   jer bridovi A i B nisu jednoliko razmaknuti. */
#define F_TAKT 84000000.0f
#define RPM_K (60.0f * F_TAKT / ENKODER_CPR)
#define CIKLUSA_FILTRA 64
#define PRSTEN 8

static TIM_HandleTypeDef htim2;
static volatile uint32_t zadnji_rub = 0;
static volatile uint32_t rubovi[PRSTEN];
static volatile uint32_t broj_rubova = 0;
static int32_t prosla_poz = 0;
static uint32_t prosli_rub = 0, prosli_broj = 0;
static int32_t ref_poz = 0;
static uint32_t ref_rub = 0;
static int ref_valjan = 0;
static float brzina = 0.0f;

void enkoder_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    TIM_Encoder_InitTypeDef enc = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_TIM2_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(GPIOA, &gpio);

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 0;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 0xFFFFFFFF;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    enc.EncoderMode = TIM_ENCODERMODE_TI12;
    enc.IC1Polarity = TIM_ICPOLARITY_RISING;
    enc.IC1Selection = TIM_ICSELECTION_DIRECTTI;
    enc.IC1Prescaler = TIM_ICPSC_DIV1;
    enc.IC1Filter = 5;
    enc.IC2Polarity = TIM_ICPOLARITY_RISING;
    enc.IC2Selection = TIM_ICSELECTION_DIRECTTI;
    enc.IC2Prescaler = TIM_ICPSC_DIV1;
    enc.IC2Filter = 5;
    HAL_TIM_Encoder_Init(&htim2, &enc);
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    __HAL_RCC_SYSCFG_CLK_ENABLE();
    SYSCFG->EXTICR[0] &= ~(SYSCFG_EXTICR1_EXTI0 | SYSCFG_EXTICR1_EXTI1);
    EXTI->RTSR |= EXTI_RTSR_TR0 | EXTI_RTSR_TR1;
    EXTI->FTSR |= EXTI_FTSR_TR0 | EXTI_FTSR_TR1;
    EXTI->PR = EXTI_PR_PR0 | EXTI_PR_PR1;
    EXTI->IMR |= EXTI_IMR_MR0 | EXTI_IMR_MR1;
    HAL_NVIC_SetPriority(EXTI0_IRQn, 0, 0);
    HAL_NVIC_SetPriority(EXTI1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    HAL_NVIC_EnableIRQ(EXTI1_IRQn);
}

static inline void zapamti_rub(void)
{
    uint32_t t = DWT->CYCCNT;
    rubovi[broj_rubova % PRSTEN] = t;
    broj_rubova++;
    zadnji_rub = t;
}

void EXTI0_IRQHandler(void)
{
    zapamti_rub();
    EXTI->PR = EXTI_PR_PR0;
}

void EXTI1_IRQHandler(void)
{
    zapamti_rub();
    EXTI->PR = EXTI_PR_PR1;
}

static int32_t pozicija(void)
{
    return (int32_t)__HAL_TIM_GET_COUNTER(&htim2);
}

/* Pozicija i trenutak zadnjeg brida koji si odgovaraju (ceka se digitalni filtar TIM2) */
static int32_t uskladi(uint32_t *rub, uint32_t *broj, uint32_t *zadnji)
{
    int32_t poz;
    do {
        *broj = broj_rubova;
        *rub = zadnji_rub;
        while (DWT->CYCCNT - *rub < CIKLUSA_FILTRA) {
        }
        poz = pozicija();
        for (int i = 0; i < 4; i++) zadnji[i] = rubovi[(*broj - 1 - i) % PRSTEN];
    } while (*broj != broj_rubova);
    return poz;
}

void enkoder_reset(void)
{
    uint32_t z[4];
    prosla_poz = uskladi(&prosli_rub, &prosli_broj, z);
    prosli_rub = DWT->CYCCNT;
    ref_valjan = 0;
    brzina = 0.0f;
}

static int brzina_istog_brida(int32_t poz, int32_t pomak, uint32_t novih, const uint32_t *zadnji)
{
    int32_t s = pomak > 0 ? 1 : -1;
    if (novih != (uint32_t)(pomak * s)) {
        ref_valjan = 0;
        return 0;
    }
    for (int32_t m = 0; m < 4 && m < (int32_t)novih; m++) {
        int32_t p = poz - m * s;
        if ((p & 3) != 0) continue;
        int ok = ref_valjan && (p - ref_poz) * s >= 4;
        if (ok) brzina = (p - ref_poz) * RPM_K / (float)(zadnji[m] - ref_rub);
        ref_poz = p;
        ref_rub = zadnji[m];
        ref_valjan = 1;
        return ok;
    }
    return 1;
}

/* Jednom u svakom koraku Ts: vraca poziciju, brzinu [o/min] sprema u *v */
int32_t enkoder_mjeri(float *v)
{
    uint32_t rub, broj, zadnji[4];
    int32_t poz = uskladi(&rub, &broj, zadnji);
    int32_t pomak = poz - prosla_poz;

    if (pomak != 0) {
        if (!brzina_istog_brida(poz, pomak, broj - prosli_broj, zadnji))
            brzina = pomak * RPM_K / (float)(rub - prosli_rub);
        prosla_poz = poz;
        prosli_rub = rub;
        prosli_broj = broj;
    } else {
        /* bez novog brida brzina ne moze biti veca od jednog impulsa od zadnjeg brida */
        float granica = RPM_K / (float)(DWT->CYCCNT - prosli_rub);
        if (fabsf(brzina) > granica) brzina = copysignf(granica, brzina);
    }
    *v = brzina;
    return poz;
}
