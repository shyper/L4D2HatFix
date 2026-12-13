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
extern Status NtClose(Handle);
extern void hatfix_worker_entry(void);

#include "log.h"

#define TITLE_ID 0x454108D4u
// client_360.dll (TU6): the hat achievement's "read from TitleData" method.
#define READER 0x884A4368u
#define PATCH_SITE (READER + 0x30u)
#define ORIGINAL_LOAD 0x8903002Bu   // lbz r8, 0x2B(r3)
#define PATCHED_LOAD 0x39000000u    // li  r8, 0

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

// A plain store, as other DashLaunch plugins patch title code on RGH/JTAG consoles, then the
// data cache line is written back and the instruction cache line invalidated.
static void write_word(volatile uint32_t *address, uint32_t value)
{
    *address = value;
    __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0\n\tsync\n\tisync"
                     : : "r"(address) : "memory");
}

static void sleep_ms(uint32_t ms)
{
    const int64_t interval = -(int64_t)ms * 10000;
    KeDelayExecutionThread(1, 0, &interval);
}

// "Patched #n", with n counting the patches since the console started.
static void log_patch(uint32_t count)
{
    // Static, so the compiler copies no template (and needs no memcpy); only this thread uses it.
    static char line[] = "L4D2 TU6 found: hat counter read disabled (patch #00000).\r\n";
    char *digit = line + 50;
    for (int i = 4; i >= 0; --i, count /= 10)
        digit[i] = (char)('0' + count % 10);
    log_line(line);
}

// While L4D2 runs, the patch site is checked every 10 ms and patched whenever it holds the
// original instruction. That also covers a loader that writes the page again after the first
// patch, and the title restarting under the same title ID. With another build, the check slows
// down to every 500 ms after about 30 s.
static uint32_t hatfix_thread(void *unused)
{
    (void)unused;
    uint32_t others = 0;
    uint32_t patches = 0;
    int reported_other = 0;
    while (!__atomic_load_n(&stopping, __ATOMIC_ACQUIRE)) {
        if (XamGetCurrentTitleId() != TITLE_ID) {
            others = 0;
            sleep_ms(500);
            continue;
        }
        uint32_t state = site_state();
        if (state == SITE_ORIGINAL) {
            write_word((volatile uint32_t *)PATCH_SITE, PATCHED_LOAD);
            // Logged only after the patch, so a slow disk can never delay it.
            log_patch(++patches);
        }
        if (state == SITE_OTHER && others < 3000 && ++others == 3000 && !reported_other) {
            reported_other = 1;
            log_line("L4D2 started, but not the expected TU6 build. Nothing changed.\r\n");
        }
        sleep_ms(others >= 3000 ? 500 : 10);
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
        // One line per boot: shows that DashLaunch loaded the plugin.
        start_log("L4D2HatFix 1.0.1 loaded.\r\n");
        __atomic_store_n(&stopping, 0, __ATOMIC_RELEASE);
        // A system thread (2) pinned to hardware thread 2: unpinned, a system thread created from a DLL's entry
        // point is never scheduled (Xbox360-Series-Controllers-Native, docs/INTERNALS.md; jessenic/xsdk src/plugin.c).
        if (ExCreateThread(&worker, 65536, 0, hatfix_worker_entry, hatfix_thread, 0, 0x2u | (1u << 2) << 24) < 0)
            worker = 0;
    } else if (reason == 0 && worker) {
        __atomic_store_n(&stopping, 1, __ATOMIC_RELEASE);
        NtWaitForSingleObjectEx(worker, 0, 0, 0);
        NtClose(worker);
        worker = 0;
    }
    return 1;
}
