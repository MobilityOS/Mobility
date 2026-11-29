;
; PROJECT:    Mobility
; FILE:       Mobility.Platform.x64.Assembly.asm
; PURPOSE:    Implementation for Mobility Runtime x64 Specific Assembly Parts
;
; LICENSE:    The MIT License
;
; MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
;

.CODE

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformDisableInterrupts(MO_VOID);
; -----------------------------------------------------------------------------
MoPlatformDisableInterrupts PROC
    cli
    ret
MoPlatformDisableInterrupts ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformEnableInterrupts(MO_VOID);
; -----------------------------------------------------------------------------
MoPlatformEnableInterrupts PROC
    sti
    ret
MoPlatformEnableInterrupts ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformLoadGlobalDescriptorTable(
;     _Mo_In_ PMO_PLATFORM_X64_PSEUDO_DESCRIPTOR Descriptor);
; -----------------------------------------------------------------------------
MoPlatformLoadGlobalDescriptorTable PROC
    ; RCX = Descriptor

    lgdt FWORD PTR [rcx]
    ret
MoPlatformLoadGlobalDescriptorTable ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformSetCodeSegmentSelector(
;     _Mo_In_ MO_UINT16 CodeSelector);
; -----------------------------------------------------------------------------
MoPlatformSetCodeSegmentSelector PROC
    ; CX = CodeSelector

    ; Set the code segment selector.
    movzx rdx, cx

    ; Set the new return address.
    lea rcx, NewReturnAddress

    push rdx
    push rcx

    ; Perform a far return for switch to the new code segment.
    retfq

NewReturnAddress:

    ; Return to the caller.
    ret
MoPlatformSetCodeSegmentSelector ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformSetDataSegmentSelectors(
;     _Mo_In_ MO_UINT16 DataSelector);
; -----------------------------------------------------------------------------
MoPlatformSetDataSegmentSelectors PROC
    ; CX = DataSelector

    mov ss, cx
    mov ds, cx
    mov es, cx
    mov fs, cx
    mov gs, cx
    ret
MoPlatformSetDataSegmentSelectors ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformLoadTaskRegister(
;     _Mo_In_ MO_UINT16 TssSelector);
; -----------------------------------------------------------------------------
MoPlatformLoadTaskRegister PROC
    ; CX = TssSelector

    ltr cx
    ret
MoPlatformLoadTaskRegister ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_VOID MOAPI MoPlatformSwitchToNewStack(
;     _Mo_In_ MO_POINTER StackTopAddress,
;     _Mo_In_ PMO_PLATFORM_X64_STACK_SWITCH_ROUTINE FunctionAddress);
; -----------------------------------------------------------------------------
MoPlatformSwitchToNewStack PROC
    ; RCX = StackTopAddress
    ; RDX = FunctionAddress

    ; Ensure the new stack top is 16-byte aligned, and reserve 32-byte shadow
    ; space for register parameters (rcx, rdx, r8 & r9) per x64 ABI.
    and rcx, -16
    lea rsp, [rcx - 20h]

    ; Terminate the previous stack frame chain and clear parameter registers.
    xor ebp, ebp
    mov rax, rdx
    xor ecx, ecx
    xor edx, edx

    ; Call the function.
    call rax

    ; If the function returns, we halt because the stack has been switched
    ; and we cannot return to the original caller.
    cli
HaltLoop:
    hlt
    jmp HaltLoop
MoPlatformSwitchToNewStack ENDP

.DATA

ALIGN 8
; -----------------------------------------------------------------------------
; MO_EXTERN_C PMO_PLATFORM_X64_INTERRUPT_HANDLER* MoPlatformInterruptHandlerTable;
; -----------------------------------------------------------------------------
; The length of the pointed interrupt handler table must be 256 entries.
PUBLIC MoPlatformInterruptHandlerTable
MoPlatformInterruptHandlerTable QWORD 0

.CODE

; -----------------------------------------------------------------------------
; MoPlatformInterruptCommonEntry
; -----------------------------------------------------------------------------
; The follow algorithm is used for the common interrupt routine.
MoPlatformInterruptCommonEntry PROC FRAME
    .PUSHFRAME CODE
    .ALLOCSTACK 8
    cli

    ; All interrupt handlers are invoked through interrupt gates, so IF flag
    ; automatically cleared at the entry point

    push rbp
    .PUSHREG rbp
    mov rbp, rsp
    .SETFRAME rbp, 0
    .ENDPROLOG

    ; Stack:
    ; +---------------------+ <-- 16-byte aligned ensured by processor
    ; +    Old SS           +
    ; +---------------------+
    ; +    Old RSP          +
    ; +---------------------+
    ; +    RFlags           +
    ; +---------------------+
    ; +    CS               +
    ; +---------------------+
    ; +    RIP              +
    ; +---------------------+
    ; +    Error Code       +
    ; +---------------------+
    ; +    Vector Number    +
    ; +---------------------+
    ; +    RBP              +
    ; +---------------------+ <-- RBP, 16-byte aligned

    ; Since here the stack pointer is 16-byte aligned, so
    ; MO_PLATFORM_X64_FXSAVE_AREA of PMO_PLATFORM_X64_INTERRUPT_CONTEXT
    ; is 16-byte aligned

    ; MO_UINT64 Rdi, Rsi, Rbp, Rsp, Rbx, Rdx, Rcx, Rax;
    ; MO_UINT64 R8, R9, R10, R11, R12, R13, R14, R15;

    push r15
    push r14
    push r13
    push r12
    push r11
    push r10
    push r9
    push r8
    push rax
    push rcx
    push rdx
    push rbx
    push qword ptr [rbp + 48] ; RSP
    push qword ptr [rbp] ; RBP
    push rsi
    push rdi

    ; MO_UINT64 Gs, Fs, Es, Ds, Cs, Ss;
    ;insure high 16 bits of each is zero

    movzx rax, word ptr [rbp + 56]
    push rax ; for ss
    movzx rax, word ptr [rbp + 32]
    push rax ; for cs
    mov rax, ds
    push rax
    mov rax, es
    push rax
    mov rax, fs
    push rax
    mov rax, gs
    push rax

    ; MO_UINT64 Rip;
    push qword ptr [rbp + 24]

    ; MO_UINT64 Gdtr[2], Idtr[2];
    ;
    ; convert struct IA32_DESCRIPTOR { MO_UINT16 Limit; MO_UINT64 Base; }
    ; to      struct                 { MO_UINT64 Base; MO_UINT64 Limit; }

    xor eax, eax ; rax=0
    push rax ; push 16 bytes
    push rax
    sidt [rsp] ; store 10 bytes
    mov cx, [rsp] ; cx = MO_UINT16 Limit
    mov rax, [rsp + 2] ; rax = MO_UINT64 Base
    mov [rsp], rax ; rsp[0] = MO_UINT64 Base
    mov [rsp + 8], cx ; rsp[1] = MO_UINT64 Limit
    ; Upper 6bytes 48bits are zero because of push 0 and sidt did not write
    ; there.

    xor eax, eax ; Again, sgdt instead of sidt.
    push rax
    push rax
    sgdt [rsp]
    mov cx, [rsp]
    mov rax, [rsp + 2]
    mov [rsp], rax
    mov [rsp + 8], cx

    ; MO_UINT64 Ldtr, Tr;

    xor eax, eax
    str ax
    push rax
    sldt ax
    push rax

    ; MO_UINT64 RFlags;
    push qword ptr [rbp + 40]

    ; MO_UINT64 Cr0, Cr1, Cr2, Cr3, Cr4, Cr8;

    mov rax, cr8
    push rax
    mov rax, cr4
    or rax, 208h
    mov cr4, rax
    push rax
    mov rax, cr3
    push rax
    mov rax, cr2
    push rax
    xor eax, eax
    push rax
    mov rax, cr0
    push rax

    ; MO_UINT64 Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;

    mov rax, dr7
    push rax
    mov rax, dr6
    push rax
    mov rax, dr3
    push rax
    mov rax, dr2
    push rax
    mov rax, dr1
    push rax
    mov rax, dr0
    push rax

    ; MO_PLATFORM_X64_FXSAVE_AREA FxSaveState;

    sub rsp, 512
    mov rcx, rsp
    fxsave [rcx]

    ; Calling convention requires that Direction flag is clear
    cld

    ; MO_UINT64 ExceptionData;
    push qword ptr [rbp + 16]

    ; Call into exception handler
    movzx rcx, byte ptr [rbp + 8]
    mov rax, qword ptr [MoPlatformInterruptHandlerTable]
    test rax, rax ; NULL?
    jz SkipCallInterruptHandler
    mov rax, [rax + rcx * 8]
    test rax, rax ; NULL?
    jz SkipCallInterruptHandler;

    ; Prepare parameter and call
    mov rdx, rsp

    ; Per X64 calling convention, allocate maximum parameter stack space and
    ; make sure RSP is 16-byte aligned

    sub rsp, 4 * 8 + 8
    call rax
    add rsp, 4 * 8 + 8

SkipCallInterruptHandler:
    ; BUGBUG: This should not be necessary, but it's currently true that
    ; interrupt handlers enable interrupts
    cli
    ; MO_UINT64 ExceptionData;
    add rsp, 8

    ; MO_PLATFORM_X64_FXSAVE_AREA FxSaveState;

    mov rcx, rsp
    fxrstor [rcx]
    add rsp, 512

    ; MO_UINT64 Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;
    ; Skip restoration of DRx registers to support in-circuit emulators or
    ; debuggers set breakpoint in interrupt/exception context
    add rsp, 8 * 6

    ; MO_UINT64 Cr0, Cr1, Cr2, Cr3, Cr4, Cr8;
    pop rax
    mov cr0, rax
    add rsp, 8 ; not for Cr1
    pop rax
    mov cr2, rax
    pop rax
    mov cr3, rax
    pop rax
    mov cr4, rax
    pop rax
    mov cr8, rax

    ; MO_UINT64 RFlags;
    pop qword ptr [rbp + 40]

    ; MO_UINT64 Ldtr, Tr;
    ; MO_UINT64 Gdtr[2], Idtr[2];
    ; Do not let these registers change.
    add rsp, 48

    ; MO_UINT64 Rip;
    pop qword ptr [rbp + 24]

    ; MO_UINT64 Gs, Fs, Es, Ds, Cs, Ss;
    pop rax
    ; mov gs, rax ; not for gs
    pop rax
    ; mov fs, rax ; not for fs
    ; (FS and GS are not used, so not restored.)
    pop rax
    mov es, rax
    pop rax
    mov ds, rax
    pop qword ptr [rbp + 32] ; cs for iretq
    pop qword ptr [rbp + 56] ; ss for iretq

    ; MO_UINT64 Rdi, Rsi, Rbp, Rsp, Rbx, Rdx, Rcx, Rax;
    ; MO_UINT64 R8, R9, R10, R11, R12, R13, R14, R15;

    pop rdi
    pop rsi
    add rsp, 8 ; not for rbp
    pop qword ptr [rbp + 48] ; rsp for iretq
    pop rbx
    pop rdx
    pop rcx
    pop rax
    pop r8
    pop r9
    pop r10
    pop r11
    pop r12
    pop r13
    pop r14
    pop r15

    mov rsp, rbp
    mov rbp, qword ptr[rbp]
    add rsp, 24
    iretq

MoPlatformInterruptCommonEntry ENDP

; -----------------------------------------------------------------------------
; MO_EXTERN_C MO_UINT64 MoPlatformInterruptDescriptorTableHandlers[256];
; -----------------------------------------------------------------------------
; These are the actual interrupt vector entry points. The macros below ensure
; that the vector always pushes an error code and the vector number to the stack
; before calling into MoPlatformInterruptCommonEntry. Some interrupts come
; pre-populated with an error code and do not need an extra one pushed.
; N.B. Each entry must be no more than 8 bytes and must be 8-byte aligned.
; This allows the C code to compute the address of each vector as an offset
; from MoPlatformInterruptDescriptorTableHandlers.
ALIGN 8
PUBLIC MoPlatformInterruptDescriptorTableHandlers
MoPlatformInterruptDescriptorTableHandlers LABEL BYTE
Vector = 0
REPEAT 256
ALIGN 8

    ; The following exceptions have error codes associated with them:
    ;   8 - Double Fault (#DF)
    ;   10 - Invalid TSS (#TS)
    ;   11 - Segment Not Present (#NP)
    ;   12 - Stack-Segment Fault (#SS)
    ;   13 - General Protection Fault (#GP)
    ;   14 - Page Fault (#PF)
    ;   17 - Alignment Check (#AC)
    ;   21 - Control Protection Exception (#CP)
    ;   29 - VMM Communication Exception (#VC, AMD)
    ;   30 - Security Exception (#SX, AMD)
    ; For all other interrupts, a dummy error code is pushed.
    DummyCodeNeeded = 1
    IF Vector EQ 8
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 10
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 11
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 12
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 13
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 14
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 17
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 21
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 29
        DummyCodeNeeded = 0
    ELSEIF Vector EQ 30
        DummyCodeNeeded = 0
    ENDIF

    IF DummyCodeNeeded
        ; Push a dummy error code. Use rax to get a 1-byte instruction to fit.
        push rax
    ENDIF

    ; Must use LOW(Vector) to ensure only use 2-byte instruction to push vector
    ; number.
    push LOW(Vector)
    jmp MoPlatformInterruptCommonEntry

Vector = Vector + 1
ENDM
.ERRNZ ($ - MoPlatformInterruptDescriptorTableHandlers) - (256 * 8)

END
