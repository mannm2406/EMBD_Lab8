#include <stdint.h>
#include "tm4c123gh6pm.h"


#define RLVAL 319 //for 50khz
#define MATCHVAL 159 // 50% duty cycle

// Forward declaration of ISR
void GPIOPortF_Handler(void);

int main(void) {
    // 1) Enable clocks for Port F and Timer0
    SYSCTL_RCGCGPIO_R |= (1U << 5);  // enable Port F
    SYSCTL_RCGCTIMER_R |= (1U << 0); // enable Timer0
    volatile int delay = SYSCTL_RCGCGPIO_R; // dummy read to allow clocks to start

    // 2) Configure PF1 for T0CCP1 (PWM output)
    GPIO_PORTF_AFSEL_R |= (1U << 1);   // alternate function enable
    GPIO_PORTF_PCTL_R &= ~(0xF << 4);  // clear PMC1
    GPIO_PORTF_PCTL_R |= (0x7 << 4);   // set PMC1 = 7 (T0CCP1)
    GPIO_PORTF_DEN_R  |= (1U << 1);    // digital enable
    GPIO_PORTF_AMSEL_R &= ~(1U << 1);  // disable analog

    // 3) Configure PF0 and PF4 for button inputs with interrupts
    GPIO_PORTF_LOCK_R = 0x4C4F434B;    // unlock PF0 (it’s NMI by default)
    GPIO_PORTF_CR_R  |= (1U << 0);     // allow changes to PF0
    GPIO_PORTF_DIR_R &= ~((1U << 0) | (1U << 4)); // PF0, PF4 as inputs
    GPIO_PORTF_DEN_R |= (1U << 0) | (1U << 4);    // digital enable
    GPIO_PORTF_PUR_R |= (1U << 0) | (1U << 4);    // pull-ups enabled

    // Configure interrupts on PF0 and PF4
    GPIO_PORTF_IS_R  &= ~((1U << 0) | (1U << 4)); // edge-sensitive
    GPIO_PORTF_IBE_R &= ~((1U << 0) | (1U << 4)); // not both edges
    GPIO_PORTF_IEV_R &= ~((1U << 0) | (1U << 4)); // falling edge trigger
    GPIO_PORTF_ICR_R |= (1U << 0) | (1U << 4);    // clear any prior interrupts
    GPIO_PORTF_IM_R  |= (1U << 0) | (1U << 4);    // unmask interrupts

    // Enable GPIOF interrupt in NVIC
    NVIC_EN0_R |= (1U << 30);           // IRQ30 = GPIO Port F

    // 4) Configure Timer0B for PWM
    TIMER0_CTL_R &= ~(1U << 8);        // disable Timer0B during config
    TIMER0_CFG_R = 0x4;                // 16-bit timer configuration

    TIMER0_TBMR_R &= ~0xFF;            // clear TBMR fields
    TIMER0_TBMR_R |= 0x2;              // periodic timer mode
    TIMER0_TBMR_R |= (1U << 3);        // TBAMS = 1, PWM mode

    // Optional: set output high on reload
    TIMER0_CTL_R |= (1U << 11);        // TBPLO = 1


    TIMER0_TBPR_R = 0;                 // no prescaler
    TIMER0_TBILR_R = RLVAL;             // interval load = 1599
    TIMER0_TBMATCHR_R = MATCHVAL;           // 50% duty cycle

    TIMER0_CTL_R |= (1U << 8);         // enable Timer0B

    while (1) {
        // Main loop does nothing, PWM and interrupts run in hardware/ISR
    }
}

volatile int duty = 50;  // start at 50%

// Interrupt handler for Port F
void GPIOPortF_Handler(void) {
    // Check PF0 -> Increase duty by 5%
    if (GPIO_PORTF_RIS_R & (1U << 0)) {
        GPIO_PORTF_ICR_R = (1U << 0);  // clear interrupt

        if (duty <= 95) {
            duty += 5;
        }
    }

    // Check PF4 -> Decrease duty by 5%
    if (GPIO_PORTF_RIS_R & (1U << 4)) {
        GPIO_PORTF_ICR_R = (1U << 4);  // clear interrupt

        if (duty >= 5) {
            duty -= 5;
        }
    }

    // Update match value
    uint32_t match = RLVAL - (duty * (RLVAL + 1)) / 100;
    TIMER0_TBMATCHR_R = match;
}
