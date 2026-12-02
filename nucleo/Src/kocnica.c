#include "pogon.h"
#include <math.h>

/* tip: 0 bez, 1 konstantno, 2 skok, 3 impuls, 4 pravokutni, 5 sinus, 6 rampa */

static volatile int tip = 0;
static volatile float kut_a = 0, kut_b = 0;
static volatile uint32_t t_poc = 0, period = 1;
static uint32_t n = 0;

int kocnica_postavi(int novi_tip, float a, float b, uint32_t t0, uint32_t T)
{
    if (novi_tip < 0 || novi_tip > 6) return 0;
    if (a < 0 || a > 180 || b < 0 || b > 180) return 0;
    kut_a = a;
    kut_b = b;
    t_poc = t0;
    period = T > 0 ? T : 1;
    n = 0;
    tip = novi_tip;
    return 1;
}

void kocnica_reset(void)
{
    n = 0;
}

static float kut_profila(void)
{
    float a = kut_a, b = kut_b;
    if (tip == 0) return 0;
    if (tip == 1) return b;
    if (n < t_poc) return a;

    uint32_t t = n - t_poc;
    switch (tip) {
    case 2:
        return b;
    case 3:
        return t < period ? b : a;
    case 4:
        return (t % period) < period / 2 ? b : a;
    case 5:
        return a + (b - a) * 0.5f * (1.0f - cosf(6.2831853f * (float)(t % period) / (float)period));
    case 6:
        return t < period ? a + (b - a) * (float)t / (float)period : b;
    default:
        return 0;
    }
}

float kocnica_korak(void)
{
    float kut = kut_profila();
    servo_kut(kut);
    n++;
    return kut;
}

void kocnica_otpusti(void)
{
    servo_kut(0);
}
