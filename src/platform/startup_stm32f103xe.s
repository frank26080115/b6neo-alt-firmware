/* Cortex-M3 application entry after the SkyRC bootloader handoff. */

.syntax unified
.cpu cortex-m3
.thumb
/* The reset path and weak handlers preserve the ABI's 8-byte stack alignment. */
.eabi_attribute 25, 1

#ifdef __ARMCC_VERSION
#define APP_STACK_TOP Image$$APP_STACK$$ZI$$Limit
.global __use_no_semihosting
.global __ARM_use_no_argv
.global __use_two_region_memory
#else
#define APP_STACK_TOP __stack_top
#endif

.section .text.Reset_Handler, "ax", %progbits
.global Reset_Handler
.type Reset_Handler, %function
.thumb_func
Reset_Handler:
    cpsid i
    movs r0, #0
    msr control, r0
    msr basepri, r0
    isb
    ldr r0, =APP_STACK_TOP
    msr msp, r0

#ifdef B6NEO_STANDALONE_GAME
    /* Hold the charger outputs inactive before touching C runtime storage. */
    ldr r0, =0xE000ED08 /* SCB VTOR */
    ldr r1, =__vector_table
    str r1, [r0]
    dsb
    isb
    bl b6neo_early_safe_outputs
#endif

#ifdef __ARMCC_VERSION
    /* Arm's C runtime initializes the scatter-loaded data and enters main. */
    b __main
#else
    /* Copy the initialized data from flash to SRAM. */
    ldr r0, =__data_load
    ldr r1, =__data_start
    ldr r2, =__data_end
.Lcopy_data:
    cmp r1, r2
    bhs .Lzero_bss_start
    ldr r3, [r0], #4
    str r3, [r1], #4
    b .Lcopy_data

.Lzero_bss_start:
    ldr r1, =__bss_start
    ldr r2, =__bss_end
    movs r3, #0
.Lzero_bss:
    cmp r1, r2
    bhs .Lenter_application
    str r3, [r1], #4
    b .Lzero_bss

.Lenter_application:
    bl SystemInit
    cpsie f
    cpsie i
    bl main
    b Default_Handler
#endif
.size Reset_Handler, . - Reset_Handler
.ltorg

#ifdef __ARMCC_VERSION
.section .text.__user_setup_stackheap, "ax", %progbits
.global __user_setup_stackheap
.type __user_setup_stackheap, %function
.thumb_func
__user_setup_stackheap:
    /* MSP is already set. Return aligned heap base, heap limit and stack limit. */
    ldr r0, =Image$$RW_APP$$ZI$$Limit
    adds r0, #7
    bic r0, r0, #7
    ldr r2, =Image$$APP_STACK$$ZI$$Base
    mov r3, r2
    bx lr
.size __user_setup_stackheap, . - __user_setup_stackheap
.ltorg
#endif

.section .text.Default_Handler, "ax", %progbits
.type Default_Handler, %function
.thumb_func
Default_Handler:
#ifdef B6NEO_STANDALONE_GAME
    b b6neo_fatal_halt
#else
    b .
#endif
.size Default_Handler, . - Default_Handler

/* A strong handler with the same name overrides the default vector. */
.macro vector handler
    .word \handler
    .weak \handler
    .thumb_set \handler, Default_Handler
.endm

.section .isr_vector, "a", %progbits
.balign 512
.global __vector_table
.type __vector_table, %object
__vector_table:
    .word APP_STACK_TOP
    .word Reset_Handler
    vector NMI_Handler
    vector HardFault_Handler
    vector MemManage_Handler
    vector BusFault_Handler
    vector UsageFault_Handler
    .word 0, 0, 0, 0
    vector SVC_Handler
    vector DebugMon_Handler
    .word 0
    vector PendSV_Handler
    vector SysTick_Handler

    /* STM32F103xE IRQ order follows the ST device header. */
    vector WWDG_IRQHandler
    vector PVD_IRQHandler
    vector TAMPER_IRQHandler
    vector RTC_IRQHandler
    vector FLASH_IRQHandler
    vector RCC_IRQHandler
    vector EXTI0_IRQHandler
    vector EXTI1_IRQHandler
    vector EXTI2_IRQHandler
    vector EXTI3_IRQHandler
    vector EXTI4_IRQHandler
    vector DMA1_Channel1_IRQHandler
    vector DMA1_Channel2_IRQHandler
    vector DMA1_Channel3_IRQHandler
    vector DMA1_Channel4_IRQHandler
    vector DMA1_Channel5_IRQHandler
    vector DMA1_Channel6_IRQHandler
    vector DMA1_Channel7_IRQHandler
    vector ADC1_2_IRQHandler
    vector USB_HP_CAN1_TX_IRQHandler
    vector USB_LP_CAN1_RX0_IRQHandler
    vector CAN1_RX1_IRQHandler
    vector CAN1_SCE_IRQHandler
    vector EXTI9_5_IRQHandler
    vector TIM1_BRK_IRQHandler
    vector TIM1_UP_IRQHandler
    vector TIM1_TRG_COM_IRQHandler
    vector TIM1_CC_IRQHandler
    vector TIM2_IRQHandler
    vector TIM3_IRQHandler
    vector TIM4_IRQHandler
    vector I2C1_EV_IRQHandler
    vector I2C1_ER_IRQHandler
    vector I2C2_EV_IRQHandler
    vector I2C2_ER_IRQHandler
    vector SPI1_IRQHandler
    vector SPI2_IRQHandler
    vector USART1_IRQHandler
    vector USART2_IRQHandler
    vector USART3_IRQHandler
    vector EXTI15_10_IRQHandler
    vector RTC_Alarm_IRQHandler
    vector USBWakeUp_IRQHandler
    vector TIM8_BRK_IRQHandler
    vector TIM8_UP_IRQHandler
    vector TIM8_TRG_COM_IRQHandler
    vector TIM8_CC_IRQHandler
    vector ADC3_IRQHandler
    vector FSMC_IRQHandler
    vector SDIO_IRQHandler
    vector TIM5_IRQHandler
    vector SPI3_IRQHandler
    vector UART4_IRQHandler
    vector UART5_IRQHandler
    vector TIM6_IRQHandler
    vector TIM7_IRQHandler
    vector DMA2_Channel1_IRQHandler
    vector DMA2_Channel2_IRQHandler
    vector DMA2_Channel3_IRQHandler
    vector DMA2_Channel4_5_IRQHandler
.size __vector_table, . - __vector_table

.section .note.GNU-stack, "", %progbits
