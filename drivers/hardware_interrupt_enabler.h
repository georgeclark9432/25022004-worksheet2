#ifndef INCLUDE_HARDWARE_INTERRUPT_ENABLER_H
#define INCLUDE_HARDWARE_INTERRUPT_ENABLER_H

void enable_hardware_interrupts(void);
void disable_hardware_interrupts(void);
void wait_for_interrupt(void);
void halt_cpu(void);

#endif
