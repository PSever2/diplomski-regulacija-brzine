# Regulacija brzine vrtnje istosmjernog motora pri promjenjivom opterećenju

Programski kod uz diplomski rad *Regulacija brzine vrtnje istosmjernog motora s reduktorom pri promjenjivom momentu opterećenja* (Patrick Sever, Fakultet strojarstva i brodogradnje, Sveučilište u Zagrebu, 2026).

Repozitorij sadrži samo kod potreban za identifikaciju, projektiranje regulatora, simulaciju i ispitivanje na postavu. Izmjereni podaci nisu uključeni.

## MATLAB (`matlab/`)

Skripte se pokreću redom:

| Datoteka | Namjena |
|---|---|
| `identifikacija.m` | Pokus u otvorenom krugu (stepenice i PRBS), Hammersteinov model: statička karakteristika s mrtvom zonom i linearni model prvog reda. Sprema `rezultati/model.mat`. |
| `model_kocnice.m` | Pokusi sa stalnim faktorom vođenja i kočnicom na zadanom kutu, model poremećaja kočnice. Sprema `rezultati/kocnica.mat`. |
| `regulatori.m` | Projektiranje regulatora: P s unaprijednim djelovanjem, PI po optimumu dvostrukog odnosa, LQR s integralnim djelovanjem i LQG s Kalmanovim filtrom. Sprema `rezultati/regulatori.mat`. |
| `pokusi.m` | Pokusi u zatvorenom krugu na postavu i usporedba sa simulacijom (IAE, propad brzine). |
| `kalman_teret.m` | Procjena momenta kočenja Kalmanovim filtrom iz snimljenih mjerenja. |

Pomoćne funkcije:

- `simulacija.m`: zatvoreni krug s Hammersteinovim modelom i modelom kočnice.
- `regulator_korak.m`: jedan korak regulatora, isti zakon kao `regulator.c` na mikroupravljaču.
- `kut_kocnice.m`: zadani kut kočnice, isti račun kao `kocnica.c`.
- `stm_spoji.m`, `stm_regulator.m`, `stm_kocnica.m`, `stm_pokus.m`: serijska komunikacija s mikroupravljačem.

Mapa `rezultati/` sadrži identificirani model, model kočnice i parametre regulatora iz rada, pa se `regulatori.m` može pokrenuti bez postava. Ostale skripte trebaju izmjerene podatke u mapi `podaci/` ili, uz `snimi = true`, spojen postav.

## Firmware (`nucleo/`)

Program za razvojnu pločicu NUCLEO-F411RE (STM32F411RE). Vrijeme uzorkovanja je 2 ms.

| Datoteka | Namjena |
|---|---|
| `main.c` | Petlja uzorkovanja: mjerenje brzine, profil, regulator, PWM i kočnica. |
| `enkoder.c` | Mjerenje brzine M/T metodom (TIM2 i EXTI). |
| `regulator.c` | Opći diskretni regulator u prostoru stanja i inverzna statička karakteristika. |
| `kocnica.c` | Profili kuta servo motora kočnice. |
| `pokus.c` | Profil reference ili faktora vođenja i spremanje uzoraka. |
| `komunikacija.c` | USART2 prema računalu, 460 800 Bd. |
| `periferija.c` | PWM 20 kHz (TIM1), servo 50 Hz (TIM3), A/D pretvornik s DMA prijenosom. |

Za prevođenje su potrebni STM32CubeIDE (GCC za ARM) i biblioteke iz paketa STM32CubeF4 (HAL i CMSIS), startup datoteka `startup_stm32f411xe.s` te linker skripta `STM32F411RETX_FLASH.ld`. Skripta `izgradi.ps1` očekuje ih u mapi zadanoj parametrom `-Stm` (podmape `Drivers\HAL`, `Drivers\CMSIS`, `Startup`):

```powershell
.\nucleo\izgradi.ps1 -Stm C:\put\do\stm32 -Upisi
```
