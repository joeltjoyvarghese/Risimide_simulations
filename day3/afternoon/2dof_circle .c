
#include "halo.h"
#include <stdio.h>
#include <math.h>

#define PI 3.141592653589793
#define RAD_TO_DEG(rad) ((rad) * 180.0 / PI)

#define L1 10.0
#define L2 10.0

/* Servo angle to PWM duty */
unsigned int angle_to_duty_us(unsigned int angle)
{
    if (angle > 180)
        angle = 180;

    return 40000 + (angle * 40000) / 180;
}

/* Inverse Kinematics */
int inverse_kinematics(float x, float y,
                       float* t1, float* t2)
{
    float d = (x*x + y*y - L1*L1 - L2*L2)
              / (2.0 * L1 * L2);

    /* Check workspace */
    if (d > 1.0 || d < -1.0)
        return 0;

    float theta2 = acos(d);

    float theta1 = atan2(y, x) -
                   atan2(L2 * sin(theta2),
                         L1 + L2 * cos(theta2));

    *t1 = RAD_TO_DEG(theta1);
    *t2 = RAD_TO_DEG(theta2);

    /* Check servo limits */
    if (*t1 < 0 || *t1 > 180 ||
        *t2 < 0 || *t2 > 180)
        return 0;

    return 1;
}

/* Move End Effector */
void move_to(float x, float y)
{
    float t1, t2;

    if (!inverse_kinematics(x, y, &t1, &t2))
        return;

    WRITE_REGISTER(0x40004004,
                   angle_to_duty_us((unsigned int)t1));

    WRITE_REGISTER(0x40004044,
                   angle_to_duty_us((unsigned int)t2));

    delay_us(200);
}

/* PWM Initialization */
void initialize_pwm(void)
{
    WRITE_REGISTER(0x40004000, 800000);
    WRITE_REGISTER(0x40004040, 800000);

    WRITE_REGISTER(0x40004008, 0x01);
    WRITE_REGISTER(0x40004048, 0x01);
}

/* Draw Complete Circle */
void draw_circle(void)
{
    float xc = 0.0;
    float yc = 12.0;
    float radius = 5.0;

    int steps = 120;

    for (int i = 0; i <= steps; i++)
    {
        float angle = (2.0 * PI * i) / steps;

        float x = xc + radius * cos(angle);
        float y = yc + radius * sin(angle);

        move_to(x, y);
    }
}

/* Main */
void fw_main(void)
{
    initialize_pwm();

    while (1)
    {
        draw_circle();
    }
}
