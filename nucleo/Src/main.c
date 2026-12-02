#include "stm32f4xx_hal.h"
#include "pogon.h"
#include <stdio.h>
#include <stdlib.h>

#define WATCHDOG_MS 4000

TIM_HandleTypeDef htim5;
static uint32_t zadnja_poruka = 0;

static void naredba(const char *red);
static void posalji_uzorke(void);
static void uzorkovanje_init(void);

int main(void)
{
    HAL_Init();
    takt_init();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    motor_init();
    enkoder_init();
    struja_init();
    servo_init();
    uart_init();
    uzorkovanje_init();
    uart_posalji("SPREMAN\n");

    char red[64];
    while (1) {
        while (uart_procitaj_red(red, sizeof(red))) {
            zadnja_poruka = HAL_GetTick();
            naredba(red);
        }
        posalji_uzorke();

        /* ako MATLAB prestane slati poruke, motor se gasi */
        if (pokus_nacin() != STOP && HAL_GetTick() - zadnja_poruka > WATCHDOG_MS) {
            pokus_zaustavi();
            uart_posalji("WATCHDOG\n");
        }
    }
}

static void naredba(const char *red)
{
    char odg[64];
    char *p;

    switch (red[0]) {
    case 'H':
        break;
    case 'I':
        snprintf(odg, sizeof(odg), "INFO,%d,%d,%d\n", TS_US, ENKODER_CPR, 20);
        uart_posalji(odg);
        break;
    case 'C':  /* brisanje profila */
        pokus_zaustavi();
        pokus_obrisi();
        uart_posalji("OK,C\n");
        break;
    case 'D': {  /* D <vrijednost> <broj uzoraka> */
        long v = strtol(red + 1, &p, 10);
        long n = strtol(p, NULL, 10);
        if (!pokus_dodaj((int16_t)v, (uint16_t)n)) uart_posalji("ERR,D\n");
        break;
    }
    case 'N':
        snprintf(odg, sizeof(odg), "N,%d\n", pokus_broj_segmenata());
        uart_posalji(odg);
        break;
    case 'O':
        pokus_pokreni(OTVORENO);
        uart_posalji("OK,O\n");
        break;
    case 'R':
        pokus_pokreni(REGULACIJA);
        uart_posalji("OK,R\n");
        break;
    case 'G': {  /* G <redni broj> <vrijednost>: parametar regulatora */
        long i = strtol(red + 1, &p, 10);
        if (!regulator_postavi((int)i, strtof(p, NULL))) uart_posalji("ERR,G\n");
        break;
    }
    case 'V':
        snprintf(odg, sizeof(odg), "V,%ld\n", (long)(regulator_zbroj() * 100.0f));
        uart_posalji(odg);
        break;
    case 'B': {  /* B <tip> <a> <b> <t0 ms> <T ms>: profil kocenja */
        p = (char *)red + 1;
        long tip = strtol(p, &p, 10);
        float a = strtof(p, &p);
        float b = strtof(p, &p);
        long t0 = strtol(p, &p, 10);
        long T = strtol(p, NULL, 10);
        if (t0 >= 0 && T >= 0 && kocnica_postavi((int)tip, a, b, t0 * 1000 / TS_US, T * 1000 / TS_US))
            uart_posalji("OK,B\n");
        else
            uart_posalji("ERR,B\n");
        break;
    }
    case 'S':
        pokus_zaustavi();
        uart_posalji("OK,S\n");
        break;
    default:
        uart_posalji("ERR,?\n");
        break;
    }
}

static void posalji_uzorke(void)
{
    Uzorak u;
    char tekst[80];
    int kraj = pokus_zavrsen();

    while (pokus_uzmi_uzorak(&u)) {
        snprintf(tekst, sizeof(tekst), "%lu,%d,%d,%ld,%d,%u,%u,%d\n", (unsigned long)u.k, u.ref, u.u,
                 (long)u.poz, u.brzina, u.adc_r, u.adc_l, u.kut);
        uart_posalji(tekst);
    }
    if (kraj) {
        snprintf(tekst, sizeof(tekst), "KRAJ,%lu\n", (unsigned long)pokus_izgubljeni());
        uart_posalji(tekst);
    }
}

/* TIM5: 1 MHz, prekid svakih TS_US = 2000 us */
static void uzorkovanje_init(void)
{
    __HAL_RCC_TIM5_CLK_ENABLE();
    htim5.Instance = TIM5;
    htim5.Init.Prescaler = 83;
    htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim5.Init.Period = TS_US - 1;
    htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim5);
    HAL_NVIC_SetPriority(TIM5_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM5_IRQn);
    HAL_TIM_Base_Start_IT(&htim5);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM5) pokus_korak();
}

void TIM5_IRQHandler(void) { HAL_TIM_IRQHandler(&htim5); }
void USART2_IRQHandler(void) { uart_prekid(); }
void SysTick_Handler(void) { HAL_IncTick(); }

static void greska(void)
{
    motor_postavi(0);
    motor_omoguci(0);
    while (1) {
    }
}

void HardFault_Handler(void) { greska(); }
void MemManage_Handler(void) { greska(); }
void BusFault_Handler(void) { greska(); }
void UsageFault_Handler(void) { greska(); }
void NMI_Handler(void) { }
void SVC_Handler(void) { }
void DebugMon_Handler(void) { }
void PendSV_Handler(void) { }
