#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/pwm.h"
#include "pico/multicore.h"

#define LED 25

#define UART_ID uart1
#define BAUD_RATE 115200

#define UART_TX_PIN 0
#define UART_RX_PIN 1

#define STEER 12
#define PWM 13
#define BACK 14
#define FWD 15

#define WRAP_VAL 65535
#define CLKDIV 38.14f
uint slice_num;

float max_steer = acos(-1.0) / 9.0;
float max_velocity = 1.5;
volatile float steer;
volatile float velocity;

float absf(float x) {
    if (x < 0) { return -x; }
    return x;
}

float map(float x, float in_min, float in_max, float out_min, float out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

void initialize() {
    stdio_init_all();

    gpio_init(LED);
    gpio_set_dir(LED, GPIO_OUT);
    gpio_put(LED, 1);

    uart_init(UART_ID, BAUD_RATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
    
    gpio_init(FWD);
    gpio_set_dir(FWD, GPIO_OUT);
    gpio_put(FWD, 1);

    gpio_init(BACK);
    gpio_set_dir(BACK, GPIO_OUT);
    gpio_put(BACK, 0);

    slice_num = pwm_gpio_to_slice_num(STEER);
    pwm_set_wrap(slice_num, WRAP_VAL);
    pwm_set_clkdiv(slice_num, CLKDIV);
    pwm_set_chan_level(slice_num, PWM_CHAN_A, 0);
    pwm_set_chan_level(slice_num, PWM_CHAN_B, 0);
    pwm_set_enabled(slice_num, true);

    gpio_init(STEER);
    gpio_set_function(STEER, GPIO_FUNC_PWM);    

    gpio_init(PWM);
    gpio_set_function(PWM, GPIO_FUNC_PWM);

}

void core1_entry()
{
    char buffer[100];
    int index = 0;
    char curr;

    while (true)
    {
        if (uart_is_readable(UART_ID))
        {
            curr = uart_getc(uart0);
            // printf("%s\n", buffer);
            
            if (curr == '(') {
                memset(buffer, 0, sizeof(buffer));
                index = 0;
            } else if (curr == ')') {
                buffer[index] = '\0';

                float steer_, velocity_ = 0;
                if (sscanf(buffer, "%f,%f,%f", &steer_, &velocity_) == 2)
                {
                    steer = -steer_;
                    velocity = velocity_;
                }
            } else if (index < 100) {
                buffer[index++] = curr;
                // printf("Adding %c to buffer.\n", curr);
            }
        }
    }
}

int main()
{
    initialize();
    multicore_launch_core1(core1_entry);

    while (true) {
        printf("Velocity: %f\tSteer: %f\n", velocity, steer);
        
        pwm_set_chan_level(slice_num, PWM_CHAN_A, (int) (map(steer, -max_steer, max_steer, 2130, 7590)));
        pwm_set_chan_level(slice_num, PWM_CHAN_B, (int) ((absf(velocity) / max_velocity) * WRAP_VAL));

        int dir = (velocity > 0);
        gpio_put(FWD, dir);
        gpio_put(BACK, !dir);
    }
}
