    .text
    # Keep Xenon's complete nonvolatile GPRs across the PPC32 compiler ABI.
    .macro XBOX_ENTRY name, target
    .globl \name
\name:
    mflr 12
    stwu 1, -288(1)
    stw 12, 120(1)
    mfcr 12
    stw 12, 124(1)
    .irp gpr,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    std \gpr, (128 + (\gpr - 14) * 8)(1)
    .endr
    bl \target
    .irp gpr,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    ld \gpr, (128 + (\gpr - 14) * 8)(1)
    .endr
    lwz 12, 124(1)
    mtcrf 255, 12
    lwz 12, 120(1)
    mtlr 12
    addi 1, 1, 288
    blr
    .endm

    XBOX_ENTRY hatfix_entry_bridge, hatfix_entry
    XBOX_ENTRY hatfix_worker_entry, thread_start

    .macro IMPORT name, ordinal, library
    .section .data.import_slots,"aw",@progbits
    .balign 4
.Lslot_\name:
    .long \ordinal

    .section .text.imports,"ax",@progbits
    .balign 16
    .globl \name
\name:
    mflr 12
    stwu 1, -128(1)
    stw 12, 120(1)
    bl .Lthunk_\name
    lwz 12, 120(1)
    mtlr 12
    addi 1, 1, 128
    blr
    .balign 16
.Lthunk_\name:
    .long \ordinal
    .long \ordinal
    .long 0
    .long 0

    .section .xsdk.imports,"",@progbits
    .long .Lslot_\name
    .long .Lthunk_\name
    .long \ordinal
    .long 0
    .asciz "\library"
    .balign 16
    .endm

    IMPORT XamGetCurrentTitleId, 0x1cf, xam.xex
    IMPORT ExCreateThread, 0x0d, xboxkrnl.exe
    IMPORT ExTerminateThread, 0x19, xboxkrnl.exe
    IMPORT KeDelayExecutionThread, 0x5a, xboxkrnl.exe
    IMPORT MmIsAddressValid, 0xbf, xboxkrnl.exe
    IMPORT MmQueryAddressProtect, 0xc4, xboxkrnl.exe
    IMPORT MmSetAddressProtect, 0xc7, xboxkrnl.exe
    IMPORT NtWaitForSingleObjectEx, 0xfd, xboxkrnl.exe
    IMPORT NtClose, 0xcf, xboxkrnl.exe
