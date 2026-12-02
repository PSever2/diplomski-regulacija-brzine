#include "pogon.h"

/* Profil je niz segmenata (vrijednost, broj uzoraka). U otvorenom krugu vrijednost je
   PWM u 0.1 %, a u regulaciji referenca brzine u 0.1 o/min. */
#define VEL_REDA 1024

typedef struct {
    int16_t vrijednost;
    uint16_t broj_uzoraka;
} Segment;

static Segment profil[MAX_SEGMENATA];
static int broj_segmenata = 0;

static volatile Nacin nacin = STOP;
static volatile int zavrsen = 0;
static int segment = 0;
static uint16_t uzorak_u_segmentu = 0;
static uint32_t k = 0;

static Uzorak red[VEL_REDA];
static volatile uint16_t glava = 0, rep = 0;
static volatile uint32_t izgubljeni = 0;

void pokus_obrisi(void)
{
    broj_segmenata = 0;
}

int pokus_dodaj(int16_t vrijednost, uint16_t broj_uzoraka)
{
    if (broj_segmenata >= MAX_SEGMENATA || broj_uzoraka == 0) return 0;
    profil[broj_segmenata].vrijednost = vrijednost;
    profil[broj_segmenata].broj_uzoraka = broj_uzoraka;
    broj_segmenata++;
    return 1;
}

int pokus_broj_segmenata(void)
{
    return broj_segmenata;
}

void pokus_pokreni(Nacin novi)
{
    if (broj_segmenata == 0) return;
    segment = 0;
    uzorak_u_segmentu = 0;
    k = 0;
    zavrsen = 0;
    glava = rep = 0;
    izgubljeni = 0;
    enkoder_reset();
    regulator_reset();
    kocnica_reset();
    motor_postavi(0);
    motor_omoguci(1);
    nacin = novi;
}

void pokus_zaustavi(void)
{
    if (nacin != STOP) zavrsen = 1;
    nacin = STOP;
    motor_postavi(0);
    motor_omoguci(0);
    kocnica_otpusti();
}

Nacin pokus_nacin(void)
{
    return nacin;
}

int pokus_zavrsen(void)
{
    if (!zavrsen) return 0;
    zavrsen = 0;
    return 1;
}

static void spremi(int16_t ref, int16_t u, int32_t poz, float brzina, float kut)
{
    uint16_t sljedeci = (glava + 1) % VEL_REDA;
    if (sljedeci == rep) {
        izgubljeni++;
        return;
    }
    red[glava].k = k;
    red[glava].ref = ref;
    red[glava].u = u;
    red[glava].poz = poz;
    red[glava].brzina = (int16_t)(brzina * 10.0f);
    red[glava].kut = (int16_t)(kut * 10.0f);
    struja_srednja(&red[glava].adc_r, &red[glava].adc_l);
    glava = sljedeci;
}

/* Prekid TIM5 svakih Ts = 2 ms */
void pokus_korak(void)
{
    if (nacin == STOP) return;

    float brzina;
    int32_t poz = enkoder_mjeri(&brzina);

    if (segment >= broj_segmenata) {
        pokus_zaustavi();
        return;
    }
    int16_t vrijednost = profil[segment].vrijednost;

    float u;
    if (nacin == OTVORENO)
        u = vrijednost / 10.0f;
    else
        u = regulator_korak(vrijednost / 10.0f, brzina);

    motor_postavi(u);
    spremi(vrijednost, (int16_t)(u * 10.0f), poz, brzina, kocnica_korak());

    k++;
    uzorak_u_segmentu++;
    if (uzorak_u_segmentu >= profil[segment].broj_uzoraka) {
        uzorak_u_segmentu = 0;
        segment++;
    }
}

int pokus_uzmi_uzorak(Uzorak *uzorak)
{
    if (rep == glava) return 0;
    *uzorak = red[rep];
    rep = (rep + 1) % VEL_REDA;
    return 1;
}

uint32_t pokus_izgubljeni(void)
{
    return izgubljeni;
}
