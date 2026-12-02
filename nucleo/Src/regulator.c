#include "pogon.h"

/* v = C x + D [r; y],  w = ogranici(v),  x(k+1) = A x + B [r; y; w],  u = f^-1(w) */

static RegParametri par;
static float x[REG_MAX_RED];

int regulator_postavi(int indeks, float vrijednost)
{
    if (indeks < 0 || indeks >= (int)REG_BROJ_PARAMETARA) return 0;
    ((float *)&par)[indeks] = vrijednost;
    return 1;
}

float regulator_zbroj(void)
{
    float zbroj = 0;
    for (int i = 0; i < (int)REG_BROJ_PARAMETARA; i++) zbroj += ((float *)&par)[i];
    return zbroj;
}

void regulator_reset(void)
{
    for (int i = 0; i < REG_MAX_RED; i++) x[i] = 0;
}

static float inverzna(float w)
{
    int n = (int)par.broj_tocaka;
    if (n < 2) return 0;
    if (w <= par.tab_w[0]) return par.tab_u[0];
    for (int i = 1; i < n; i++) {
        if (w <= par.tab_w[i]) {
            float s = (w - par.tab_w[i - 1]) / (par.tab_w[i] - par.tab_w[i - 1]);
            return par.tab_u[i - 1] + s * (par.tab_u[i] - par.tab_u[i - 1]);
        }
    }
    return par.tab_u[n - 1];
}

float regulator_korak(float r, float y)
{
    int n = (int)par.red;
    if (n < 0 || n > REG_MAX_RED) return 0;

    float v = par.D[0] * r + par.D[1] * y;
    for (int i = 0; i < n; i++) v += par.C[i] * x[i];

    float w = v;
    if (w > par.w_max) w = par.w_max;
    if (w < par.w_min) w = par.w_min;

    float x_novi[REG_MAX_RED];
    for (int i = 0; i < n; i++) {
        x_novi[i] = par.B[3 * i] * r + par.B[3 * i + 1] * y + par.B[3 * i + 2] * w;
        for (int j = 0; j < n; j++) x_novi[i] += par.A[REG_MAX_RED * i + j] * x[j];
    }
    for (int i = 0; i < n; i++) x[i] = x_novi[i];

    return inverzna(w);
}
