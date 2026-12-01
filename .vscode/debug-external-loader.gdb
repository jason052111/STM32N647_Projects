break loader_debug_result_breakpoint
display/d *(volatile int *)&g_loader_state
display/d *(volatile int *)&g_loader_init_state
display/d *(volatile int *)&g_loader_map_state
display/x *(volatile unsigned int *)&g_loader_flash_clock_hz
display/d *(volatile unsigned int *)&g_loader_hal_state
display/x *(volatile unsigned int *)&g_loader_hal_error
