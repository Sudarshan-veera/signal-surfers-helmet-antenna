/* ECCM helmet antenna controller: sector switching, jamming response, self-diagnosis,
 * motion aiding, channel tuning, fail-safe. Portable C99.
 * PC test:  gcc -std=c99 -Wall -Wextra -DHOST_TEST helmet_controller.c -lm && ./a.out
 *
 * MICROCONTROLLER (proposed, not yet run on hardware)
 *   STM32F411 board: Arm Cortex-M4F with FPU, up to 100 MHz, 512 KB flash,
 *   128 KB RAM, 3.3 V logic.
 *
 * SUGGESTED WIRING (change to suit your board; check every part's datasheet)
 *   CC1101 monitor receiver   SPI1: PA5 SCK, PA6 MISO, PA7 MOSI, PA4 CS
 *   BMI270 or MPU6050 gyro    I2C1: PB6 SCL, PB7 SDA
 *   Forward, reflected power  ADC: PA0, PA1 (coupler + AD8307, UHF only)
 *   PTT sense from radio      PB0, level shifted to 3.3 V
 *   Sector switch control     PB8, PB9, PB10, PA8, through the switch driver
 *   8 tuner PIN diodes        74HC595 on SPI2: PB13, PB15, PB12 latch, then drivers
 *   Never drive PIN diodes or RF switches beyond a pin's current or voltage rating.
 *
 * SETUP
 *   1. Create an STM32CubeIDE project with SPI1, SPI2, I2C1, ADC1 and GPIO.
 *   2. Add this file to the project and #include it in main.c, as it has no header.
 *      Exclude it from the build so it is not compiled twice. Leave HOST_TEST
 *      undefined and enable the hardware FPU.
 *   3. In main.c, read your sensors into Inputs and drive your pins from Outputs.
 *   4. At start: select sector 0, all diodes off, then call ctl_init().
 *   5. Call ctl_step() every 20 ms:
 *        Ctl c;  ctl_init(&c, yaw);
 *        for (;;) { read inputs; Outputs o = ctl_step(&c, &in); apply o; wait 20 ms; }
 *
 * CALIBRATION (do these on the bench, in order)
 *   1. Gyro: keep still for 5 s, average the Z rate, subtract it before integrating
 *      to yaw_deg. Anticlockwise seen from above is positive. Yaw drifts with time.
 *   2. Power detectors: apply two known levels P1, P2 and read V1, V2.
 *      slope = (V2 - V1) / (P2 - P1), P = P1 + (V - V1) / slope.
 *      g = 10^((Prefl - Pfwd) / 20), vswr = (1 + g) / (1 - g). Limit g below 1.
 *   3. RSSI: feed the same test signal into each sector path and store an offset
 *      for each, so equal signals give equal rssi[] values.
 *   4. Tuning: measure each tuner state with a VNA and update CHANNEL[].
 *   5. Thresholds: adjust JAM_PER, JAM_RSSI, HYST_DB and DWELL in cabled tests.
 *      per must come from a radio or test link that reports packet errors.
 *   6. Check fail-safe: remove power and confirm the front UHF path stays connected.
 */
#include <math.h>
#include <string.h>

#define N 4                 /* sectors: 0 front, 1 left, 2 back, 3 right (CST ports 1-4) */
#define HYST_DB     3.0f    /* another sector must be this much stronger        */
#define DWELL       10      /* minimum ticks between switches                   */
#define JAM_PER     0.30f   /* packet error rate that signals trouble           */
#define JAM_RSSI   -80.0f   /* errors with a signal above this suggest jamming  */
#define PENALTY     500     /* ticks a jammed sector is avoided                 */
#define VSWR_MAX    3.0f
#define VSWR_TICKS  5       /* consecutive bad readings before marking a fault  */

enum { ALARM_FAULT = 1, ALARM_JAMMED = 2 };

typedef struct {
    float rssi[N];   /* dBm, from the monitor receiver scanning the sectors */
    float per;       /* packet error rate on the active sector, 0..1        */
    float vswr;      /* active sector, valid only while transmitting        */
    float yaw_deg;   /* motion sensor heading, anticlockwise from above     */
    float freq_mhz;  /* channel reported by the radio: the radio decides it */
    int   ptt;       /* 1 while transmitting                                */
} Inputs;

/* tune[s]: tuner state of sector s (bit 0 = d1, bit 1 = d2) */
typedef struct { int sector; unsigned char tune[N]; int alarm; } Outputs;

typedef struct {
    Outputs out;
    int dwell, penalty[N], faulty[N], ch, bad_hits, good_hits;
    unsigned char state[N][4];   /* learned tuner state per sector and channel  */
    unsigned char tried[N][4];   /* bitmask of states that gave a high VSWR     */
    float yaw_ref;
} Ctl;

/* Channel for each tuner state, state 0 = all diodes off = primary channel.
 * Steps between states are from openEMS simulation; replace with VNA readings
 * from the built antenna. */
static const float CHANNEL[4] = { 433.0f, 425.8f, 418.5f, 411.8f };

void ctl_init(Ctl *c, float yaw_deg)
{
    memset(c, 0, sizeof *c);          /* sector 0 = hardware fail-safe path */
    c->yaw_ref = yaw_deg;
    for (int s = 0; s < N; s++)
        for (int k = 0; k < 4; k++) c->state[s][k] = (unsigned char)k;
}

static int usable(const Ctl *c, int s) { return !c->faulty[s] && !c->penalty[s]; }

static void go(Ctl *c, int s) { if (s != c->out.sector) { c->out.sector = s; c->dwell = 0; } }

static int strongest(const Ctl *c, const Inputs *in)
{
    int best = -1;
    for (int s = 0; s < N; s++)
        if (usable(c, s) && (best < 0 || in->rssi[s] > in->rssi[best])) best = s;
    return best;
}

/* Head turned: keep pointing the same way in the room. Jam memory turns too; faults do not. */
static void follow_head(Ctl *c, float yaw)
{
    float delta = remainderf(yaw - c->yaw_ref, 360.0f);
    if (fabsf(delta) <= 55.0f) return;               /* 45 deg plus margin */
    int turns = (int)lroundf(delta / 90.0f);
    int shift = ((-turns % N) + N) % N, moved[N];
    for (int s = 0; s < N; s++) moved[(s + shift) % N] = c->penalty[s];
    memcpy(c->penalty, moved, sizeof moved);
    c->out.sector = (c->out.sector + shift) % N;
    c->yaw_ref = remainderf(c->yaw_ref + 90.0f * turns, 360.0f);
}

/* While transmitting: learn whether this tuner state matches. Nothing is switched. */
static void check_match(Ctl *c, float vswr)
{
    int s = c->out.sector;
    c->bad_hits  = vswr > VSWR_MAX ? c->bad_hits + 1 : 0;
    c->good_hits = vswr > VSWR_MAX ? 0 : c->good_hits + 1;
    if (c->good_hits >= VSWR_TICKS) c->tried[s][c->ch] = 0;
    if (c->bad_hits >= VSWR_TICKS) {
        c->tried[s][c->ch] |= (unsigned char)(1u << c->out.tune[s]);
        if (c->tried[s][c->ch] == 0x0F) {             /* no state works: damaged */
            c->faulty[s] = 1;
            c->out.alarm |= ALARM_FAULT;
        }
    }
}

static void choose_sector(Ctl *c, const Inputs *in)
{
    int cur = c->out.sector;
    if (c->faulty[cur]) {
        int b = strongest(c, in);
        if (b >= 0) go(c, b);
        else for (int s = 0; s < N; s++) if (!c->faulty[s]) { go(c, s); break; }
        return;
    }

    if (in->per > JAM_PER && in->rssi[cur] > JAM_RSSI && c->dwell >= DWELL) {
        /* Strong signal but errors: do NOT chase RSSI, it may be the jammer. Go opposite first. */
        c->penalty[cur] = PENALTY;
        const int order[3] = { 2, 1, 3 };
        int i = 0;
        while (i < 3 && !usable(c, (cur + order[i]) % N)) i++;
        if (i < 3) go(c, (cur + order[i]) % N);
        else c->out.alarm |= ALARM_JAMMED;           /* ask operator for a channel change */
        return;
    }

    int jam_memory = 0;
    for (int s = 0; s < N; s++) jam_memory |= c->penalty[s];
    int best = strongest(c, in);
    if (!jam_memory && best >= 0 && c->dwell >= DWELL && in->rssi[best] > in->rssi[cur] + HYST_DB)
        go(c, best);
}

/* Nearest state to the nominal one that has not failed yet. */
static int next_state(int ch, unsigned tried)
{
    for (int d = 0; d < 4; d++) {
        if (ch - d >= 0 && !(tried >> (ch - d) & 1u)) return ch - d;
        if (ch + d < 4 && !(tried >> (ch + d) & 1u)) return ch + d;
    }
    return ch;
}

/* Tune ALL sectors to the radio's channel, so their signal strengths compare fairly. */
static void retune(Ctl *c, float mhz)
{
    c->ch = 0;
    for (int i = 1; i < 4; i++)
        if (fabsf(mhz - CHANNEL[i]) < fabsf(mhz - CHANNEL[c->ch])) c->ch = i;
    for (int s = 0; s < N; s++) {
        unsigned char *st = &c->state[s][c->ch];
        if (c->tried[s][c->ch] >> *st & 1u) *st = (unsigned char)next_state(c->ch, c->tried[s][c->ch]);
        c->out.tune[s] = *st;
    }
}

Outputs ctl_step(Ctl *c, const Inputs *in)
{
    c->dwell++;
    for (int s = 0; s < N; s++) if (c->penalty[s]) c->penalty[s]--;
    c->out.alarm &= ALARM_FAULT;                     /* fault alarm latches */

    if (in->ptt) {                                   /* never switch under RF power */
        check_match(c, in->vswr);
        return c->out;
    }
    c->bad_hits = c->good_hits = 0;
    follow_head(c, in->yaw_deg);
    choose_sector(c, in);
    retune(c, in->freq_mhz);
    return c->out;
}

#ifdef HOST_TEST
#include <stdio.h>
static Ctl c;
static Inputs in;
static int failed;
static void reset(void)
{
    ctl_init(&c, 0);
    in = (Inputs){ .rssi = { -60, -60, -60, -60 }, .vswr = 1.5f, .freq_mhz = 433 };
}
static Outputs run(int ticks) { Outputs o = c.out; while (ticks--) o = ctl_step(&c, &in); return o; }
static void check(const char *name, int ok) { printf("%s  %s\n", ok ? "PASS" : "FAIL", name); failed |= !ok; }
static void press(float vswr) { in.ptt = 1; in.vswr = vswr; run(VSWR_TICKS); in.ptt = 0; run(1); }

int main(void)
{
    reset(); in.rssi[1] = -50;            check("moves to a much stronger sector", run(20).sector == 1);
    reset(); in.rssi[1] = -58;            check("ignores a 2 dB difference", run(50).sector == 0);
    reset(); run(20); in.per = 0.8f;      run(1); in.per = 0;
    in.rssi[0] = -40;                     check("leaves jammed sector and stays away", run(100).sector == 2);
    reset(); in.ptt = 1; in.rssi[1] = -40; check("holds while transmitting", run(50).sector == 0);
    reset(); run(1); press(6);
    int moved_to = c.out.tune[0];         check("detuned sector is retuned, not called faulty", moved_to != 0 && c.out.sector == 0 && !c.out.alarm);
    press(1.5f); run(20);                 check("remembers the state that worked", c.out.tune[0] == moved_to);
    reset(); run(1); for (int i = 0; i < 4; i++) press(6);
    in.rssi[0] = -30;                     check("skips a sector when every state fails", run(50).sector != 0 && c.out.alarm == ALARM_FAULT);
    reset(); in.yaw_deg = 90;             check("head turns left, hands over to right", run(1).sector == 3);
    reset(); c.yaw_ref = 170; in.yaw_deg = -100;
                                          check("handles heading wrap-around", run(1).sector == 3);
    reset(); in.per = 0.9f; int alarmed = 0;
    for (int t = 0; t < 100; t++) alarmed |= run(1).alarm & ALARM_JAMMED;
    check("raises alarm when every sector is jammed", alarmed);
    reset(); in.freq_mhz = 418.8f;        { Outputs o = run(1);
        check("tunes all four sectors to the radio channel", o.tune[0] == 2 && o.tune[1] == 2 && o.tune[2] == 2 && o.tune[3] == 2); }
    return failed;
}
#endif
