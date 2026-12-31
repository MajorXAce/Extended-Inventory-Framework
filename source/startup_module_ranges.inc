/* Private startup preflight shared by election and the provider callback. */
static int startup_module_ranges(uintptr_t game,size_t size,uintptr_t exe,size_t exe_size)
{
    return game && size >= 0x346d568 && size <= UINTPTR_MAX-game &&
           exe && exe_size >= 0x1b135c0 && exe_size <= UINTPTR_MAX-exe;
}
