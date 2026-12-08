#include "halo.h"
#define printf sim_printf
extern int sim_printf(const char* fmt, ...);

#define GPIO_DIR_ADDR   0x40000000
#define GPIO_IN_ADDR    0x40000004
#define GPIO_OUT_ADDR   0x40000008

#define HOME_BIT_MASK   0x08u   /* GPIO 3 */
#define END_BIT_MASK    0x10u   /* GPIO 4 */

#define STEP_MM         1.0
#define MAX_TRAVEL_MM   18.5
#define MAX_PROBE_STEPS 100

static int step_once(int toward_end)
{
    unsigned int idle_val = toward_end ? 0x03u : 0x01u; /* ENABLE=1, DIR=1/0, STEP=0 */
    unsigned int step_val = toward_end ? 0x07u : 0x05u; /* STEP=1 */
    unsigned int mask     = toward_end ? END_BIT_MASK : HOME_BIT_MASK;

    WRITE_REGISTER(GPIO_OUT_ADDR, idle_val);
    delay_us(20);

    if (!(READ_REGISTER(GPIO_IN_ADDR) & mask))
    {
        /* Raise STEP to request one step. */
        WRITE_REGISTER(GPIO_OUT_ADDR, step_val);
        delay_us(20);

        /* Lower STEP to complete the pulse. */
        WRITE_REGISTER(GPIO_OUT_ADDR, idle_val);
        delay_us(200);
        return 1;
    }

    return 0;
}

void fw_main(void)
{
    int steps_from_init_to_home = 0;
    int steps_from_home_to_end = 0;

    /* Configure GPIO 0-2 as outputs and GPIO 3-4 as inputs. */
    WRITE_REGISTER(GPIO_DIR_ADDR, 0x07u);

    /* Move down toward HOME from initial position until HOME is active. */
    while (steps_from_init_to_home < MAX_PROBE_STEPS && step_once(0))
    {
        steps_from_init_to_home++;
    }

    /* From HOME (0 mm), move up toward END until END is active. */
    while (steps_from_home_to_end < MAX_PROBE_STEPS && step_once(1))
    {
        steps_from_home_to_end++;
    }

    {
        double initial_height_mm = steps_from_init_to_home * STEP_MM;
        double total_travel_mm   = steps_from_home_to_end * STEP_MM;
        double rem_upward_mm     = total_travel_mm - initial_height_mm;
        double after_5_down_init = initial_height_mm - (5.0 * STEP_MM);
        int steps_10mm_from_home = (int)(10.0 / STEP_MM);
        double after_5_down_end  = total_travel_mm - (5.0 * STEP_MM);

        if (after_5_down_init < 0.0)
        {
            after_5_down_init = 0.0;
        }

        printf("<t:i> <m:fw> Initial height above ground: %.2f mm\n", initial_height_mm);
        printf("<t:i> <m:fw> Remaining upward travel from initial position %.2f mm\n", rem_upward_mm);
        printf("<t:i> <m:fw> Height after five steps down from initial position: %.2f mm\n", after_5_down_init);
        printf("<t:i> <m:fw> Steps to raise the pen 10 mm from home: %d\n", steps_10mm_from_home);
        printf("<t:i> <m:fw> Height after five steps down from end: %.2f mm\n", after_5_down_end);
    }

    /* Keep firmware running and allow simulation time to advance. */
    while (1)
    {
        delay_us(10);
    }
}