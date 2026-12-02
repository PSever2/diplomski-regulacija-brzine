#ifndef POGON_H
#define POGON_H

#include <stdint.h>

#define TS_US 2000
#define ENKODER_CPR 4000
#define MAX_SEGMENATA 3000
#define REG_MAX_RED 4
#define REG_MAX_TABLICA 32

typedef enum { STOP = 0, OTVORENO = 1, REGULACIJA = 2 } Nacin;

/* Svi parametri su float i idu jedan iza drugoga, MATLAB ih salje po rednom broju */
typedef struct {
    float red;
    float A[REG_MAX_RED * REG_MAX_RED];
    float B[REG_MAX_RED * 3];
    float C[REG_MAX_RED];
    float D[2];
    float w_min, w_max;
    float broj_tocaka;
    float tab_w[REG_MAX_TABLICA];
    float tab_u[REG_MAX_TABLICA];
} RegParametri;

#define REG_BROJ_PARAMETARA (sizeof(RegParametri) / sizeof(float))

typedef struct {
    uint32_t k;
    int16_t ref;
    int16_t u;
    int32_t poz;
    int16_t brzina;
    int16_t kut;
    uint16_t adc_r;
    uint16_t adc_l;
} Uzorak;

/* periferija.c */
void takt_init(void);
void motor_init(void);
void motor_omoguci(int ukljuceno);
void motor_postavi(float pwm);
void servo_init(void);
void servo_kut(float kut);
void struja_init(void);
void struja_srednja(uint16_t *r_is, uint16_t *l_is);

/* komunikacija.c */
void uart_init(void);
void uart_prekid(void);
int uart_procitaj_red(char *red, int max);
void uart_posalji(const char *tekst);

/* enkoder.c */
void enkoder_init(void);
void enkoder_reset(void);
int32_t enkoder_mjeri(float *brzina);

/* regulator.c */
int regulator_postavi(int indeks, float vrijednost);
float regulator_zbroj(void);
void regulator_reset(void);
float regulator_korak(float r, float y);

/* kocnica.c */
int kocnica_postavi(int tip, float a, float b, uint32_t t0, uint32_t T);
void kocnica_reset(void);
float kocnica_korak(void);
void kocnica_otpusti(void);

/* pokus.c */
void pokus_obrisi(void);
int pokus_dodaj(int16_t vrijednost, uint16_t broj_uzoraka);
int pokus_broj_segmenata(void);
void pokus_pokreni(Nacin nacin);
void pokus_zaustavi(void);
Nacin pokus_nacin(void);
int pokus_zavrsen(void);
void pokus_korak(void);
int pokus_uzmi_uzorak(Uzorak *uzorak);
uint32_t pokus_izgubljeni(void);

#endif
