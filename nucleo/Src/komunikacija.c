#include "stm32f4xx_hal.h"
#include "pogon.h"
#include <string.h>

/* USART2 preko ST-LINK virtualnog COM porta: TX = PA2, RX = PA3, 460800 Bd */
#define VEL_SPREMNIKA 2048

static UART_HandleTypeDef huart2;
static volatile char spremnik[VEL_SPREMNIKA];
static volatile uint16_t glava = 0, rep = 0;
static char trenutni[64];
static int duljina = 0;

void uart_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance = USART2;
    huart2.Init.BaudRate = 460800;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart2);

    /* prijem bajt po bajt u kruzni spremnik, najvisi prioritet da se bajtovi ne gube */
    __HAL_UART_ENABLE_IT(&huart2, UART_IT_RXNE);
    HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

void uart_prekid(void)
{
    uint32_t sr = USART2->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        char znak = (char)(USART2->DR & 0xFF);
        uint16_t sljedeci = (glava + 1) % VEL_SPREMNIKA;
        if (sljedeci != rep) {
            spremnik[glava] = znak;
            glava = sljedeci;
        }
    }
}

int uart_procitaj_red(char *red, int max)
{
    while (rep != glava) {
        char znak = spremnik[rep];
        rep = (rep + 1) % VEL_SPREMNIKA;

        if (znak == '\r') continue;
        if (znak == '\n') {
            trenutni[duljina] = '\0';
            strncpy(red, trenutni, max - 1);
            red[max - 1] = '\0';
            int bilo = duljina;
            duljina = 0;
            if (bilo > 0) return 1;
            continue;
        }
        if (duljina < (int)sizeof(trenutni) - 1) trenutni[duljina++] = znak;
    }
    return 0;
}

void uart_posalji(const char *tekst)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)tekst, strlen(tekst), 10);
}
