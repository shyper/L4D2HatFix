// L4D2 hat-award fix: a DashLaunch plugin for Left 4 Dead 2 TU6.
//
// On every profile load, the game's hat achievement reads its counter from
// TitleData2 byte 0x2B and re-grants the L4D2 hat avatar award when the
// counter is 1. This plugin replaces that one load instruction with "use 0",
// the way the medkit reader already behaves. The profile itself stays as it
// is, so the plugin has to stay installed.
//
// The plugin changes game code only in memory, and only after it has checked
// the 16 instructions around the patch site against the TU6 build.
#include <stdint.h>

typedef void *Handle;
typedef int32_t Status;
typedef uint32_t (*ThreadRoutine)(void *);

extern uint32_t XamGetCurrentTitleId(void);
extern Status ExCreateThread(Handle *, uint32_t, uint32_t *, void *, void *, void *, uint32_t);
extern void ExTerminateThread(uint32_t);
extern Status KeDelayExecutionThread(uint32_t, uint32_t, const int64_t *);
extern Status NtWaitForSingleObjectEx(Handle, uint32_t, uint32_t, const int64_t *);
extern uint8_t MmIsAddressValid(const void *);
extern uint32_t MmQueryAddressProtect(uint32_t);
extern void MmSetAddressProtect(void *, uint32_t, uint32_t);
extern Status NtClose(Handle);
extern void hatfix_worker_entry(void);

#define TITLE_ID 0x454108D4u
// client_360.dll (TU6): the hat achievement's "read from TitleData" method.
#define READER 0x884A4368u
#define PATCH_SITE (READER + 0x30u)
#define ORIGINAL_LOAD 0x8903002Bu   // lbz r8, 0x2B(r3)
#define PATCHED_LOAD 0x39000000u    // li  r8, 0
#define PAGE_EXECUTE_READWRITE 0x40u

static const uint32_t tu6_reader[16] = {
    0x7D8802A6, 0x9181FFF8, 0xFBE1FFF0, 0x9421FFA0, 0x81440000, 0x7C8B2378, 0x7C7F1B78, 0x38800001,
    0x7D635B78, 0x812A0014, 0x7D2903A6, 0x4E800421, ORIGINAL_LOAD, 0x7FE3FB78, 0x911F0060, 0x4BDADBE5,
};
#define SITE_INDEX 12u

static Handle worker;
static uint32_t stopping;

enum { SITE_ABSENT, SITE_ORIGINAL, SITE_PATCHED, SITE_OTHER };

static uint32_t site_state(void)
{
    const volatile uint32_t *code = (const volatile uint32_t *)READER;
    if (!MmIsAddressValid((const void *)READER) ||
        !MmIsAddressValid((const void *)(READER + sizeof(tu6_reader) - 4)))
        return SITE_ABSENT;
    for (uint32_t i = 0; i != 16; ++i) {
        if (i != SITE_INDEX && code[i] != tu6_reader[i])
            return SITE_OTHER;
    }
    if (code[SITE_INDEX] == ORIGINAL_LOAD)
        return SITE_ORIGINAL;
    if (code[SITE_INDEX] == PATCHED_LOAD)
        return SITE_PATCHED;
    return SITE_OTHER;
}

static int write_word(volatile uint32_t *address, uint32_t value)
{
    uint32_t protection = MmQueryAddressProtect((uint32_t)(uintptr_t)address);
    if (!protection)
        return 0;
    void *page = (void *)((uintptr_t)address & ~(uintptr_t)0xFFF);
    MmSetAddressProtect(page, 0x1000, PAGE_EXECUTE_READWRITE);
    *address = value;
    __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0\n\tsync\n\tisync"
                     : : "r"(address) : "memory");
    MmSetAddressProtect(page, 0x1000, protection);
    return *address == value;
}

static void sleep_ms(uint32_t ms)
{
    const int64_t interval = -(int64_t)ms * 10000;
    KeDelayExecutionThread(1, 0, &interval);
}

static uint32_t hatfix_thread(void *unused)
{
    (void)unused;
    // 0 = game not running, 1 = waiting for client_360.dll, 2 = done for this run.
    uint32_t phase = 0;
    uint32_t mismatches = 0;
    while (!__atomic_load_n(&stopping, __ATOMIC_ACQUIRE)) {
        if (XamGetCurrentTitleId() != TITLE_ID) {
            phase = 0;
            sleep_ms(500);
            continue;
        }
        if (phase == 0) {
            phase = 1;
            mismatches = 0;
        }
        if (phase == 1) {
            switch (site_state()) {
            case SITE_ABSENT:
                break;
            case SITE_ORIGINAL:
                write_word((volatile uint32_t *)PATCH_SITE, PATCHED_LOAD);
                phase = 2;
                break;
            case SITE_PATCHED:
                phase = 2;
                break;
            default:
                // The module may still be loading: retry for about 30 s before giving up.
                if (++mismatches == 3000)
                    phase = 2;
                break;
            }
        }
        sleep_ms(phase == 1 ? 10 : 500);
    }
    return 0;
}

void thread_start(ThreadRoutine routine, void *argument)
{
    ExTerminateThread(routine(argument));
}

uint32_t hatfix_entry(Handle module, uint32_t reason, void *reserved)
{
    (void)module;
    (void)reserved;
    if (reason == 1 && !worker) {
        __atomic_store_n(&stopping, 0, __ATOMIC_RELEASE);
        if (ExCreateThread(&worker, 65536, 0, hatfix_worker_entry, hatfix_thread, 0, 2) < 0)
            worker = 0;
    } else if (reason == 0 && worker) {
        __atomic_store_n(&stopping, 1, __ATOMIC_RELEASE);
        NtWaitForSingleObjectEx(worker, 0, 0, 0);
        NtClose(worker);
        worker = 0;
    }
    return 1;
}
