global enable_hardware_interrupts
global disable_hardware_interrupts
global wait_for_interrupt
global halt_cpu

enable_hardware_interrupts:
    sti
    ret

disable_hardware_interrupts:
    cli
    ret

wait_for_interrupt:
    sti
    hlt
    cli
    ret

halt_cpu:
    cli
    hlt
    jmp halt_cpu
