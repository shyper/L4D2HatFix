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

    # NtCreateFile takes its ninth argument in the Xbox ABI's parameter area at 0x54(r1)
    # (as L4D2's own engine_360.dll passes it): FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT.
    .globl create_log_file
create_log_file:
    mflr 12
    stwu 1, -128(1)
    stw 12, 120(1)
    mfcr 12
    stw 12, 116(1)
    li 11, 0
    stw 11, 0x50(1)
    li 11, 0x60
    stw 11, 0x54(1)
    bl .Lthunk_NtCreateFile
    lwz 12, 116(1)
    mtcrf 255, 12
    lwz 12, 120(1)
    mtlr 12
    addi 1, 1, 128
    blr

    # Every kernel call goes through a 128-byte frame (the callee may spill r3-r10 into 0x10-0x4F of it) and keeps
    # the condition register, which the kernel's convention does not preserve but the compiler's does (cr2-cr4).
    # The thunk holds two words the loader rewrites into "lis r11 / ori r11" and then mtctr r11 / bctr, as
    # jessenic/xsdk's tools/gen_imports.py and docs/HARDWARE.md describe; with zeros there, the first kernel call
    # executes an invalid instruction.
    .macro IMPORT name, ordinal, library
    .section .rodata.import_slots,"a",@progbits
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
    mfcr 12
    stw 12, 116(1)
    bl .Lthunk_\name
    lwz 12, 116(1)
    mtcrf 255, 12
    lwz 12, 120(1)
    mtlr 12
    addi 1, 1, 128
    blr
    .balign 16
.Lthunk_\name:
    .long \ordinal
    .long \ordinal
    mtctr 11
    bctr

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
    IMPORT NtWaitForSingleObjectEx, 0xfd, xboxkrnl.exe
    IMPORT NtClose, 0xcf, xboxkrnl.exe
    IMPORT NtCreateFile, 0xd2, xboxkrnl.exe
    IMPORT NtWriteFile, 0xff, xboxkrnl.exe
    IMPORT NtQueryInformationFile, 0xe8, xboxkrnl.exe
