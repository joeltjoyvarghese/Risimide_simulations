#include "halo.h"
#define printf sim_printf
extern int sim_printf(const char* fmt, ...);

#define GPIO_DIR   0x40000000
#define GPIO_IN    0x40000004
#define GPIO_OUT   0x40000008

#define HOME_BIT_MASK   0x08u   /* GPIO 3 */
#define END_BIT_MASK    0x10u   /* GPIO 4 */

#define MAX_PROBE_STEPS 100

static int step_once(int toward_end)
{
    unsigned int idle_val = toward_end ? 0x03u : 0x01u; /* ENABLE=1, DIR=1/0, STEP=0 */
    unsigned int step_val = toward_end ? 0x07u : 0x05u; /* STEP=1 */
    unsigned int mask     = toward_end ? END_BIT_MASK : HOME_BIT_MASK;

    WRITE_REGISTER(GPIO_OUT, idle_val);
    delay_us(20);

    if (!(READ_REGISTER(GPIO_IN) & mask))
    {
        /* Raise STEP to request one step. */
        WRITE_REGISTER(GPIO_OUT, step_val);
        delay_us(20);

        /* Lower STEP to complete the pulse. */
        WRITE_REGISTER(GPIO_OUT, idle_val);
        delay_us(200);
        return 1;
    }

    return 0;
}

void fw_main(void)
{
    int home_guard = 0;
    int step_pulses_home_to_end = 0;

    /* Configure GPIO 0-2 as outputs and GPIO 3-4 as inputs. */
    WRITE_REGISTER(GPIO_DIR, 0x07u);

    /* First move down to HOME so travel starts cleanly from the home limit. */
    while (home_guard < MAX_PROBE_STEPS && step_once(0))
    {
        home_guard++;
    }

    /* Count each STEP rising/falling pulse while moving from HOME to END. */
    while (step_pulses_home_to_end < MAX_PROBE_STEPS && step_once(1))
    {
        step_pulses_home_to_end++;
    }

    printf("<t:i> <m:fw> Step pulses required from home to end limit: %d\n", step_pulses_home_to_end);

    while (1)
    {
        delay_us(10);
    }
}