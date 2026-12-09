#include "halo.h"

#define printf sim_printf
extern int sim_printf(const char* fmt, ...);

#define GPIO0_DIR  0x40000000
#define GPIO0_IN   0x40000004
#define GPIO0_OUT  0x40000008
#define GPIO1_DIR  0x40000400
#define GPIO1_IN   0x40000404
#define GPIO1_OUT  0x40000408

#define X_HOME 0x08
#define X_END 0x10

#define Z_HOME 0x20
#define Z_END 0x40
#define STEP_SIZE_X 0.01
#define STEP_SIZE_Z 0.01

void fw_main()
{
    int step = 0;
    double l, b;
    WRITE_REGISTER(GPIO0_DIR, 0xE7);
    WRITE_REGISTER(GPIO1_DIR, 0x1C);
    delay_us(20);
    printf("<t:i> <m:fw> Starting Program\n");

    step = 0;
    while (!(READ_REGISTER(GPIO0_IN) & X_END)) {
        WRITE_REGISTER(GPIO0_OUT, 0x67);
        WRITE_REGISTER(GPIO0_OUT, 0x63);
        WRITE_REGISTER(GPIO0_OUT, 0x67);
        WRITE_REGISTER(GPIO0_OUT, 0x63);
        step = step + 2;
        delay_us(2);
    }
    l = step * 0.01;
    printf("<t:i> <m:fw> X-Axis End Reached with %d steps\n", step);
    printf("<t:i> <m:fw> Distance is %.2fcm\n",l);

    step = 0;
    while (!(READ_REGISTER(GPIO1_IN) & Z_END)) {
        WRITE_REGISTER(GPIO1_OUT, 0x1C);
        WRITE_REGISTER(GPIO1_OUT, 0xC);
        WRITE_REGISTER(GPIO1_OUT, 0x1C);
        WRITE_REGISTER(GPIO1_OUT, 0xC);
        step = step + 2;
        delay_us(2);
    }
    b =  step * 0.01;
    printf("<t:i> <m:fw> Z-Axis End Reached with %d steps\n", step);
    printf("<t:i> <m:fw> Distance is %.2fcm\n",b);

    printf("<t:i> <m:fw> Total Area: %.2fcm (%.2fmm)\n", l*b, l*b*10);

    while (1)
    {
        delay_us(10);
    }
}