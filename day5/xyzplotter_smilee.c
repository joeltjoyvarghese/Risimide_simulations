#include "halo.h"
#include <stdio.h>
#include <math.h>

#define printf sim_printf
extern int sim_printf(const char* fmt, ...);

/* GPIO registers */
#define GPIO0_DIR  0x40000000
#define GPIO0_IN   0x40000004
#define GPIO0_OUT  0x40000008

#define GPIO1_DIR  0x40000400
#define GPIO1_IN   0x40000404
#define GPIO1_OUT  0x40000408

/* Limit switches */
#define X_END   0x10
#define Z_END   0x40
#define Y_HOME  0x01
#define Y_END   0x02

/* Stepper control bits */
#define X_DIR_BIT   0x02
#define X_STEP_BIT  0x04

#define Y_EN_BIT    0x20
#define Y_DIR_BIT   0x40
#define Y_STEP_BIT  0x80

#define Z_DIR_BIT   0x08
#define Z_STEP_BIT  0x10

#define X_IDLE  0x67
#define Z_IDLE  0x1C

#define STEP_SIZE 0.01
#define PI 3.14159265358979

/* Output state */
static unsigned int g0 = X_IDLE;
static unsigned int g1 = Z_IDLE;

static int pos_x = 0;
static int pos_z = 0;
static int pen_is_up = 0;


/* ---------------- GPIO DIRECTION ---------------- */

static void x_dir(int fwd)
{
    if (fwd)
        g0 |= X_DIR_BIT;
    else
        g0 &= ~X_DIR_BIT;

    WRITE_REGISTER(GPIO0_OUT, g0);
    delay_us(5);
}

static void y_dir(int fwd)
{
    if (fwd)
        g0 |= Y_DIR_BIT;
    else
        g0 &= ~Y_DIR_BIT;

    WRITE_REGISTER(GPIO0_OUT, g0);
    delay_us(5);
}

static void z_dir(int fwd)
{
    if (fwd)
        g1 |= Z_DIR_BIT;
    else
        g1 &= ~Z_DIR_BIT;

    WRITE_REGISTER(GPIO1_OUT, g1);
    delay_us(5);
}


/* ---------------- STEPPER PULSES ---------------- */

static void x_step(void)
{
    WRITE_REGISTER(GPIO0_OUT, g0 | X_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 & ~X_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 | X_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 & ~X_STEP_BIT);
    delay_us(2);
}

static void y_step(void)
{
    WRITE_REGISTER(GPIO0_OUT, g0 | Y_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 & ~Y_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 | Y_STEP_BIT);
    WRITE_REGISTER(GPIO0_OUT, g0 & ~Y_STEP_BIT);
    delay_us(2);
}

static void z_step(void)
{
    WRITE_REGISTER(GPIO1_OUT, g1 | Z_STEP_BIT);
    WRITE_REGISTER(GPIO1_OUT, g1 & ~Z_STEP_BIT);
    WRITE_REGISTER(GPIO1_OUT, g1 | Z_STEP_BIT);
    WRITE_REGISTER(GPIO1_OUT, g1 & ~Z_STEP_BIT);
    delay_us(2);
}


/* ---------------- PEN CONTROL ---------------- */

/* Y HOME = pen down
   Y END  = pen up */

static void pen_up(void)
{
    if (pen_is_up)
        return;

    y_dir(1);

    int timeout = 0;

    while (!(READ_REGISTER(GPIO1_IN) & Y_END))
    {
        y_step();

        if (++timeout > 10000)
        {
            printf("<t:e> Y END not reached\n");
            while (1) delay_us(10);
        }
    }

    pen_is_up = 1;
    delay_us(100);
}

static void pen_down(void)
{
    if (!pen_is_up)
        return;

    y_dir(0);

    int timeout = 0;

    while (!(READ_REGISTER(GPIO1_IN) & Y_HOME))
    {
        y_step();

        if (++timeout > 10000)
        {
            printf("<t:e> Y HOME not reached\n");
            while (1) delay_us(10);
        }
    }

    pen_is_up = 0;
    delay_us(100);
}


/* ---------------- POSITION CONTROL ---------------- */

static void step_rel(int dx, int dz)
{
    if (dx)
    {
        x_dir(dx > 0);
        x_step();
        pos_x += dx;
    }

    if (dz)
    {
        z_dir(dz > 0);
        z_step();
        pos_z += dz;
    }
}

static void move_to(int tx, int tz)
{
    int dx = tx - pos_x;
    int dz = tz - pos_z;

    int ax = dx < 0 ? -dx : dx;
    int az = dz < 0 ? -dz : dz;

    int n = ax > az ? ax : az;

    if (n == 0)
        return;

    int ex = 0;
    int ez = 0;

    for (int i = 0; i < n; i++)
    {
        ex += ax;
        ez += az;

        int sx = 0;
        int sz = 0;

        if (ex >= n)
        {
            ex -= n;
            sx = dx > 0 ? 1 : -1;
        }

        if (ez >= n)
        {
            ez -= n;
            sz = dz > 0 ? 1 : -1;
        }

        step_rel(sx, sz);
    }
}


/* ---------------- NEAREST POINT ---------------- */

/* Finds the point on a circle closest in direction
   to the current plotter position. */

static void nearest_offset(int cx, int cz, int r,
                           int *sx, int *sz)
{
    double dx = pos_x - cx;
    double dz = pos_z - cz;

    double length = sqrt(dx * dx + dz * dz);

    if (length < 1.0)
    {
        *sx = r;
        *sz = 0;
        return;
    }

    *sx = (int)(dx * r / length + (dx >= 0 ? 0.5 : -0.5));
    *sz = (int)(dz * r / length + (dz >= 0 ? 0.5 : -0.5));

    if (*sx == 0 && *sz == 0)
        *sx = r;
}


/* ---------------- ARC DRAWING ---------------- */

/*
   ccw = 1 : Counter-clockwise
   ccw = 0 : Clockwise

   Pen is lifted during positioning.
   Pen is lowered only while drawing.
*/

static void draw_arc(int cx, int cz, int r,
                     int sx, int sz,
                     int ex, int ez,
                     int ccw)
{
    int x = sx;
    int z = sz;

    long r2 = (long)r * r;

    /* Move without drawing */
    pen_up();

    move_to(cx + sx, cz + sz);

    /* Start drawing */
    pen_down();

    for (int it = 0; it < 8 * r + 16; it++)
    {
        int bdx = 0;
        int bdz = 0;

        long best = 0x7FFFFFFF;

        for (int dx = -1; dx <= 1; dx++)
        {
            for (int dz = -1; dz <= 1; dz++)
            {
                if (!dx && !dz)
                    continue;

                long dot;

                if (ccw)
                    dot = -(long)dx * z + (long)dz * x;
                else
                    dot = (long)dx * z - (long)dz * x;

                if (dot <= 0)
                    continue;

                long nx = x + dx;
                long nz = z + dz;

                long e = nx * nx + nz * nz - r2;

                if (e < 0)
                    e = -e;

                if (e < best)
                {
                    best = e;
                    bdx = dx;
                    bdz = dz;
                }
            }
        }

        if (!bdx && !bdz)
            break;

        step_rel(bdx, bdz);

        x += bdx;
        z += bdz;

        long ddx = x - ex;
        long ddz = z - ez;

        if (it > 3 && ddx * ddx + ddz * ddz <= 2)
            break;
    }

    pen_up();
}


/* ---------------- CIRCLE ---------------- */

static void draw_circle_near(int cx, int cz, int r)
{
    int sx, sz;

    nearest_offset(cx, cz, r, &sx, &sz);

    draw_arc(cx, cz, r,
             sx, sz,
             sx, sz,
             1);
}


/* ---------------- EYES ---------------- */

static void draw_eye(int cx, int cz, int r)
{
    int sx, sz;

    nearest_offset(cx, cz, r, &sx, &sz);

    draw_arc(cx, cz, r,
             sx, sz,
             sx, sz,
             1);
}


/* ---------------- MOUTH ---------------- */

static void draw_mouth(int cx, int cz, int r)
{
    /* Smile endpoints */
    int sx = -(r * 4) / 5;
    int sz = -(r * 3) / 5;

    int ex = -sx;
    int ez = sz;

    long dl = (long)(pos_x - (cx + sx)) *
              (pos_x - (cx + sx)) +
              (long)(pos_z - (cz + sz)) *
              (pos_z - (cz + sz));

    long dr = (long)(pos_x - (cx + ex)) *
              (pos_x - (cx + ex)) +
              (long)(pos_z - (cz + ez)) *
              (pos_z - (cz + ez));

    if (dl <= dr)
    {
        /* Left endpoint to right endpoint */
        draw_arc(cx, cz, r,
                 sx, sz,
                 ex, ez,
                 1);
    }
    else
    {
        /* Right endpoint to left endpoint */
        draw_arc(cx, cz, r,
                 ex, ez,
                 sx, sz,
                 0);
    }
}


/* ---------------- MAIN PROGRAM ---------------- */

void fw_main(void)
{
    int step = 0;
    int steps_x, steps_z;

    double l, b;

    WRITE_REGISTER(GPIO0_DIR, 0xE7);
    WRITE_REGISTER(GPIO1_DIR, 0x1C);

    delay_us(20);

    printf("<t:i> <m:fw> Starting Smiley Program\n");


    /* -------- MEASURE X -------- */

    step = 0;

    while (!(READ_REGISTER(GPIO0_IN) & X_END))
    {
        x_step();
        step++;
    }

    steps_x = step;
    l = steps_x * STEP_SIZE;

    printf("<t:i> X distance = %.2f cm\n", l);


    /* -------- MEASURE Z -------- */

    step = 0;

    while (!(READ_REGISTER(GPIO1_IN) & Z_END))
    {
        z_step();
        step++;
    }

    steps_z = step;
    b = steps_z * STEP_SIZE;

    printf("<t:i> Z distance = %.2f cm\n", b);

    pos_x = steps_x;
    pos_z = steps_z;


    /* -------- MOVE AWAY FROM END STOPS -------- */

    x_dir(0);

    while (READ_REGISTER(GPIO0_IN) & X_END)
    {
        x_step();
        pos_x--;
    }

    z_dir(0);

    while (READ_REGISTER(GPIO1_IN) & Z_END)
    {
        z_step();
        pos_z--;
    }


    /* -------- PEN INITIALIZATION -------- */

    /* Initial position is assumed to be Y HOME */

    pen_is_up = 0;
    pen_up();


    /* -------- FACE DIMENSIONS -------- */

    int cx = steps_x / 2;
    int cz = steps_z / 2;

    int half = (steps_x < steps_z ?
                steps_x : steps_z) / 2;

    int r = (half * 8) / 10;

    printf("<t:i> Circle radius = %d\n", r);


    /* -------- OUTER CIRCLE -------- */

    draw_circle_near(cx, cz, r);

    printf("<t:i> Outer circle done\n");


    /* -------- EYES -------- */

    int er = r / 10;

    if (er < 3)
        er = 3;

    int eye_dx = (r * 35) / 100;
    int eye_dz = (r * 35) / 100;

    int left_x  = cx - eye_dx;
    int right_x = cx + eye_dx;
    int eye_z   = cz + eye_dz;

    /* Draw whichever eye is closer first */

    long left_dist =
        (long)(pos_x - left_x) * (pos_x - left_x) +
        (long)(pos_z - eye_z) * (pos_z - eye_z);

    long right_dist =
        (long)(pos_x - right_x) * (pos_x - right_x) +
        (long)(pos_z - eye_z) * (pos_z - eye_z);

    if (left_dist <= right_dist)
    {
        draw_eye(left_x, eye_z, er);
        draw_eye(right_x, eye_z, er);
    }
    else
    {
        draw_eye(right_x, eye_z, er);
        draw_eye(left_x, eye_z, er);
    }

    printf("<t:i> Eyes done\n");


    /* -------- MOUTH -------- */

    int mr = (r * 55) / 100;

    int mouth_cz = cz + (r * 10) / 100;

    draw_mouth(cx, mouth_cz, mr);

    printf("<t:i> Smiley completed\n");


    /* -------- FINISH -------- */

    pen_up();

    while (1)
        delay_us(10);
}