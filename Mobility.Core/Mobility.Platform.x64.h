/*
 * PROJECT:    Mobility
 * FILE:       Mobility.Platform.x64.h
 * PURPOSE:    Definition for Mobility Runtime x64 Specific Parts
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#ifndef MOBILITY_PLATFORM_X64
#define MOBILITY_PLATFORM_X64

#include <Mile.Mobility.Portable.Types.h>

#ifdef _MSC_VER
#if (_MSC_VER >= 1200)
#pragma warning(push)
#endif
#pragma warning(disable:4201) // nameless struct/union
#endif

/*
 * @remark Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *         (December 2023)
 *           Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *             3.4.5.1 Code- and Data-Segment Descriptor Types
 *               Table 3-1. Code- and Data-Segment Types
 */
#ifndef MO_PLATFORM_X64_SEGMENT_TYPES_DEFINED
#define MO_PLATFORM_X64_SEGMENT_TYPES_DEFINED

#define MO_PLATFORM_X64_SEGMENT_TYPE_DATA_ACCESSED 0x1
#define MO_PLATFORM_X64_SEGMENT_TYPE_DATA_WRITE_ENABLE 0x2
#define MO_PLATFORM_X64_SEGMENT_TYPE_DATA_EXPANSION_DIRECTION 0x4

#define MO_PLATFORM_X64_SEGMENT_TYPE_CODE_ACCESSED 0x1
#define MO_PLATFORM_X64_SEGMENT_TYPE_CODE_READ_ENABLE 0x2
#define MO_PLATFORM_X64_SEGMENT_TYPE_CODE_CONFORMING 0x4

#define MO_PLATFORM_X64_SEGMENT_TYPE_CODE 0x8

#endif // !MO_PLATFORM_X64_SEGMENT_TYPES_DEFINED

/**
 * @brief The definition of 64-Bit Segment Descriptor.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               3.4.5 Segment Descriptors
 */
typedef union _MO_PLATFORM_X64_SEGMENT_DESCRIPTOR
{
    struct
    {
        /**
         * @brief Segment limit field (bits 0-15)
         */
        MO_UINT32 LimitLow : 16;
        /**
         * @brief Base address field (bits 0-15)
         */
        MO_UINT32 BaseLow : 16;
        /**
         * @brief Base address field (bits 16-23)
         */
        MO_UINT32 BaseMiddle : 8;
        /**
         * @brief Type field (MO_PLATFORM_X64_SEGMENT_TYPE_*)
         */
        MO_UINT32 Type : 4;
        /**
         * @brief S (descriptor type) flag (0 = system; 1 = code or data)
         */
        MO_UINT32 S : 1;
        /**
         * @brief DPL (descriptor privilege level) field
         */
        MO_UINT32 DPL : 2;
        /**
         * @brief P (segment-present) flag
         */
        MO_UINT32 P : 1;
        /**
         * @brief Segment limit field (bits 16-19)
         */
        MO_UINT32 LimitHigh : 4;
        /**
         * @brief Available for use by system software
         */
        MO_UINT32 AVL : 1;
        /**
         * @brief L (64-bit code segment) flag (IA-32e mode only)
         */
        MO_UINT32 L : 1;
        /**
         * @brief D/B (default operation size/default stack pointer size and/or
         *        upper bound) flag (0 = 16-bit segment; 1 = 32-bit segment)
         */
        MO_UINT32 DB : 1;
        /**
         * @brief G (granularity) flag
         */
        MO_UINT32 G : 1;
        /**
         * @brief Base address field (bits 24-31)
         */
        MO_UINT32 BaseHigh : 8;
    };
    MO_UINT64 RawData;
} MO_PLATFORM_X64_SEGMENT_DESCRIPTOR, *PMO_PLATFORM_X64_SEGMENT_DESCRIPTOR;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_SEGMENT_DESCRIPTOR) == 8);

/*
 * @remark Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *         (December 2023)
 *           Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *             Section 3.5 SYSTEM DESCRIPTOR TYPES
 *               Table 3-2. System-Segment and Gate-Descriptor Types
 */
#ifndef MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPES_DEFINED
#define MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPES_DEFINED

#define MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPE_LDT 0x2
#define MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPE_TSS_AVAILABLE 0x9
#define MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPE_TSS_BUSY 0xB

#endif // !MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPES_DEFINED

/**
 * @brief The definition of 64-Bit System Segment Descriptor.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               8.2.3 TSS Descriptor in 64-bit mode
 */
typedef union _MO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR
{
    struct
    {
        /**
         * @brief Segment limit field (bits 0-15)
         */
        MO_UINT32 LimitLow : 16;
        /**
         * @brief Base address field (bits 0-15)
         */
        MO_UINT32 BaseLow : 16;
        /**
         * @brief Base address field (bits 16-23)
         */
        MO_UINT32 BaseMiddleLow : 8;
        /**
         * @brief Type field (MO_PLATFORM_X64_SYSTEM_SEGMENT_TYPE_*)
         */
        MO_UINT32 Type : 4;
        /**
         * @brief Must be zero
         */
        MO_UINT32 Reserved0 : 1;
        /**
         * @brief DPL (descriptor privilege level) field
         */
        MO_UINT32 DPL : 2;
        /**
         * @brief P (segment-present) flag
         */
        MO_UINT32 P : 1;
        /**
         * @brief Segment limit field (bits 16-19)
         */
        MO_UINT32 LimitHigh : 4;
        /**
         * @brief Available for use by system software
         */
        MO_UINT32 AVL : 1;
        /**
         * @brief Must be zero
         */
        MO_UINT32 Reserved1 : 2;
        /**
         * @brief G (granularity) flag
         */
        MO_UINT32 G : 1;
        /**
         * @brief Base address field (bits 24-31)
         */
        MO_UINT32 BaseMiddleHigh : 8;
        /**
         * @brief Base address field (bits 32-63)
         */
        MO_UINT32 BaseHigh : 32;
        /**
         * @brief Must be zero
         */
        MO_UINT32 Reserved2 : 32;
    };
    MO_UINT64 RawData[2];
} MO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR, *PMO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR) == 16);

#pragma pack(push, MO_PLATFORM_X64_TASK_STATE_SEGMENT_PRAGMA_PACK, 4)
/**
 * @brief The definition of 64-Bit Task-State Segment (TSS).
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               8.7 TASK MANAGEMENT IN 64-BIT MODE
 */
typedef struct _MO_PLATFORM_X64_TASK_STATE_SEGMENT
{
    /**
     * @brief Reserved bits. Set to 0.
     */
    MO_UINT32 Reserved0;
    /**
     * @brief The full 64-bit canonical forms of the stack pointers (RSP) for
     *        privilege levels 0-2.
     */
    MO_UINT64 RSP[3];
    /**
     * @brief Reserved bits. Set to 0.
     */
    MO_UINT64 Reserved1;
    /**
     * @brief The full 64-bit canonical forms of the interrupt stack table (IST)
     *        pointers.
     */
    MO_UINT64 IST[7];
    /**
     * @brief Reserved bits. Set to 0.
     */
    MO_UINT64 Reserved2;
    /**
     * @brief Reserved bits. Set to 0.
     */
    MO_UINT16 Reserved3;
    /**
     * @brief The 16-bit offset to the I/O permission bit map from the 64-bit
     *        TSS base.
     */
    MO_UINT16 IoMapBaseAddress;
} MO_PLATFORM_X64_TASK_STATE_SEGMENT, *PMO_PLATFORM_X64_TASK_STATE_SEGMENT;
#pragma pack(pop, MO_PLATFORM_X64_TASK_STATE_SEGMENT_PRAGMA_PACK)
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_TASK_STATE_SEGMENT) == 104);

/*
 * @remark Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *         (December 2023)
 *           Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *             Section 3.5 SYSTEM DESCRIPTOR TYPES
 *               Table 3-2. System-Segment and Gate-Descriptor Types
 */
#ifndef MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPES_DEFINED
#define MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPES_DEFINED

#define MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPE_CALL 0xC
#define MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPE_INTERRUPT 0xE
#define MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPE_TRAP 0xF

#endif // !MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPES_DEFINED

/**
 * @brief The definition of 64-Bit IDT Gate Descriptor.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               Section 6.14.1 64-Bit Mode IDT
 */
typedef union _MO_PLATFORM_X64_IDT_GATE_DESCRIPTOR
{
    struct
    {
        /**
         * @brief Offset to procedure entry point field (bits 0-15)
         */
        MO_UINT16 OffsetLow;
        /**
         * @brief Segment Selector for destination code segment field
         */
        MO_UINT16 Selector;
        /**
         * @brief IST (interrupt stack table) field
         */
        MO_UINT8 IST : 3;
        /**
         * @brief Must be zero
         */
        MO_UINT8 Reserved0 : 5;
        /**
         * @brief Type field (MO_PLATFORM_X64_GATE_DESCRIPTOR_TYPE_*)
         */
        MO_UINT8 Type : 4;
        /**
         * @brief Must be zero
         */
        MO_UINT8 Reserved1 : 1;
        /**
         * @brief DPL (descriptor privilege level) field
         */
        MO_UINT8 DPL : 2;
        /**
         * @brief P (segment-present) flag
         */
        MO_UINT8 P : 1;
        /**
         * @brief Offset to procedure entry point field (bits 16-31)
         */
        MO_UINT16 OffsetMiddle;
        /**
         * @brief Offset to procedure entry point field (bits 32-63)
         */
        MO_UINT32 OffsetHigh;
        /**
         * @brief Must be zero
         */
        MO_UINT32 Reserved2;
    };
    MO_UINT64 RawData[2];
} MO_PLATFORM_X64_IDT_GATE_DESCRIPTOR, *PMO_PLATFORM_X64_IDT_GATE_DESCRIPTOR;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_IDT_GATE_DESCRIPTOR) == 16);

#pragma pack(push, MO_PLATFORM_X64_PSEUDO_DESCRIPTOR_PRAGMA_PACK, 1)
/**
 * @brief The definition of 64-Bit Pseudo Descriptor.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               3.5.1 Segment Descriptor Tables
 *                 Figure 3-11. Pseudo-Descriptor Formats
 */
typedef struct _MO_PLATFORM_X64_PSEUDO_DESCRIPTOR
{
    /**
     * @brief The size of the table in bytes subtracted by 1. This subtraction
     *        occurs because the maximum value of this field is 65535, while the
     *        GDT and IDT can be up to 65536 bytes in length. Further, no GDT or
     *        IDT can have a size of 0 bytes.
     */
    MO_UINT16 Limit;
    /**
     * @brief The 64-bit linear base address of the GDT or IDT (not the physical
     *        address, paging applies).
     */
    MO_UINT64 Base;
} MO_PLATFORM_X64_PSEUDO_DESCRIPTOR, *PMO_PLATFORM_X64_PSEUDO_DESCRIPTOR;
#pragma pack(pop, MO_PLATFORM_X64_PSEUDO_DESCRIPTOR_PRAGMA_PACK)
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_PSEUDO_DESCRIPTOR) == 10);

/**
 * @brief The definition of Page-Directory Entries that maps a page.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               4.5.4 Linear-Address Translation with 4-Level Paging and
 *               5-Level Paging
 *                 Table 4-16. Format of a Page-Directory-Pointer-Table Entry
 *                 (PDPTE) that Maps a 1-GByte Page
 *                 Table 4-18. Format of a Page-Directory Entry that Maps a
 *                 2-MByte Page
 *                 Table 4-20. Format of a Page-Table Entry that Maps a 4-KByte
 *                 Page
 */
typedef union _MO_PLATFORM_X64_PAGE_TABLE_ENTRY
{
    struct
    {
        /**
         * @brief Present; must be 1 to map a page
         */
        MO_UINT64 P : 1;
        /**
         * @brief Read/write; if 0, writes may not be allowed to the page
         *        referenced by this entry
         */
        MO_UINT64 RW : 1;
        /**
         * @brief User/supervisor; if 0, user-mode accesses are not allowed to
         *        the page referenced by this entry
         */
        MO_UINT64 US : 1;
        /**
         * @brief Page-level write-through; indirectly determines the memory
         *        type used to access the page referenced by this entry
         */
        MO_UINT64 PWT : 1;
        /**
         * @brief Page-level cache disable; indirectly determines the memory
         *        type used to access the page referenced by this entry
         */
        MO_UINT64 PCD : 1;
        /**
         * @brief Accessed; indicates whether software has accessed the page
         *        referenced by this entry
         */
        MO_UINT64 A : 1;
        /**
         * @brief Dirty; indicates whether software has written to the page
         *        referenced by this entry
         */
        MO_UINT64 D : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved0 : 1;
        /**
         * @brief Global; if CR4.PGE = 1, determines whether the translation is
         *        global; ignored otherwise
         */
        MO_UINT64 G : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved1 : 2;
        /**
         * @brief For ordinary paging, ignored; for HLAT paging, restart (if 1,
         *        linear-address translation is restarted with ordinary paging)
         */
        MO_UINT64 R : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved2 : 40;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved3 : 7;
        /**
         * @brief Protection key; if CR4.PKE = 1 or CR4.PKS = 1, this may
         *        control the page's access rights (see Section 4.6.2);
         *        otherwise, it is ignored and not used to control access rights.
         */
        MO_UINT64 ProtectionKey : 4;
        /**
         * @brief If IA32_EFER.NXE = 1, execute-disable (if 1, instruction
         *        fetches are not allowed from the page controlled by this
         *        entry); otherwise, reserved (must be 0)
         */
        MO_UINT64 XD : 1;
    };
    struct
    {
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_4K_0 : 7;
        /**
         * @brief Indirectly determines the memory type used to access the
         *        4-KByte page referenced by this entry
         */
        MO_UINT64 PAT_4K : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_4K_1 : 4;
        /**
         * @brief Physical address of the 4-KByte page referenced by this entry
         */
        MO_UINT64 PageFrameNumber_4K : 40;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_4K_2 : 12;
    };
    struct
    {
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_2M_0 : 7;
        /**
         * @brief Page size; must be 1 (otherwise, this entry references a page
         *        table)
         */
        MO_UINT64 PS_2M : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_2M_1 : 4;
        /**
         * @brief Indirectly determines the memory type used to access the
         *        2-MByte page referenced by this entry
         */
        MO_UINT64 PAT_2M : 1;
        /**
         * @brief Reserved (must be 0)
         */
        MO_UINT64 Reserved_2M_2 : 8;
        /**
         * @brief Physical address of the 2-MByte page referenced by this entry
         */
        MO_UINT64 PageFrameNumber_2M : 31;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_2M_3 : 12;
    };
    struct
    {
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_1G_0 : 7;
        /**
         * @brief Page size; must be 1 (otherwise, this entry references a page
         *        directory)
         */
        MO_UINT64 PS_1G : 1;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_1G_1 : 4;
        /**
         * @brief Indirectly determines the memory type used to access the
         *        1-GByte page referenced by this entry
         */
        MO_UINT64 PAT_1G : 1;
        /**
         * @brief Reserved (must be 0)
         */
        MO_UINT64 Reserved_1G_2 : 17;
        /**
         * @brief Physical address of the 1-GByte page referenced by this entry
         */
        MO_UINT64 PageFrameNumber_1G : 22;
        /**
         * @brief Should be determined by other structs in this union
         */
        MO_UINT64 Reserved_1G_3 : 12;
    };
    MO_UINT64 RawData;
} MO_PLATFORM_X64_PAGE_TABLE_ENTRY, *PMO_PLATFORM_X64_PAGE_TABLE_ENTRY;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_PAGE_TABLE_ENTRY) == 8);

/**
 * @brief The definition of Page-Directory Entry that maps a page table.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               4.5.4 Linear-Address Translation with 4-Level Paging and
 *               5-Level Paging
 *                 Table 4-14. Format of a PML5 Entry (PML5E) that References a
 *                 PML4 Table
 *                 Table 4-15. Format of a PML4 Entry (PML4E) that References a
 *                 Page-Directory-Pointer Table
 *                 Table 4-17. Format of a Page-Directory-Pointer-Table Entry
 *                 (PDPTE) that References a Page Directory
 *                 Table 4-19. Format of a Page-Directory Entry that References
 *                 a Page Table
 */
typedef union _MO_PLATFORM_X64_PAGE_DIRECTORY_ENTRY
{
    struct
    {
        /**
         * @brief Present; must be 1 to reference a page table
         */
        MO_UINT64 P : 1;
        /**
         * @brief Read/write; if 0, writes may not be allowed to the region
         *        controlled by this entry
         */
        MO_UINT64 RW : 1;
        /**
         * @brief User/supervisor; if 0, user-mode accesses are not allowed to
         *        the region controlled by this entry
         */
        MO_UINT64 US : 1;
        /**
         * @brief Page-level write-through; indirectly determines the memory
         *        type used to access the page table referenced by this entry
         */
        MO_UINT64 PWT : 1;
        /**
         * @brief Page-level cache disable; indirectly determines the memory
         *        type used to access the page table referenced by this entry
         */
        MO_UINT64 PCD : 1;
        /**
         * @brief Accessed; indicates whether this entry has been used for
         *        linear-address translation
         */
        MO_UINT64 A : 1;
        /**
         * @brief Reserved (must be 0)
         */
        MO_UINT64 Reserved0 : 5;
        /**
         * @brief For ordinary paging, ignored; for HLAT paging, restart (if 1,
         *        linear-address translation is restarted with ordinary paging)
         */
        MO_UINT64 R : 1;
        /**
         * @brief Physical address of 4-KByte aligned page table or directory
         *        referenced by this entry
         */
        MO_UINT64 PageTableAddress : 40;
        /**
         * @brief Reserved (must be 0)
         */
        MO_UINT64 Reserved1 : 11;
        /**
         * @brief If IA32_EFER.NXE = 1, execute-disable (if 1, instruction
         *        fetches are not allowed from the region controlled by this
         *        entry); otherwise, reserved (must be 0)
         */
        MO_UINT64 XD : 1;
    };
    MO_UINT64 RawData;
} MO_PLATFORM_X64_PAGE_DIRECTORY_ENTRY, *PMO_PLATFORM_X64_PAGE_DIRECTORY_ENTRY;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_PAGE_DIRECTORY_ENTRY) == 8);

/**
 * @brief The interrupt types for x64 architecture.
 * @remark For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 3 (3A, 3B, 3C, & 3D): System Programming Guide
 *               Section 6.3.1 External Interrupts
 *                 Table 6-1. Protected-Mode Exceptions and Interrupts
 *         - AMD64 Architecture Programmer's Manual (July 2026)
 *             Volume 2: System Programming
 *               Section 8.2 Vectors
 *                 Table 8-1. Interrupt Vector Source and Cause
 */
#ifndef MO_PLATFORM_X64_INTERRUPT_TYPES_DEFINED
#define MO_PLATFORM_X64_INTERRUPT_TYPES_DEFINED

/**
 * @brief Divide Error (#DE)
 */
#define MO_PLATFORM_X64_INTERRUPT_DIVIDE_ERROR 0
/**
 * @brief Debug Exception (#DB)
 */
#define MO_PLATFORM_X64_INTERRUPT_DEBUG_EXCEPTION 1
/**
 * @brief NMI Interrupt
 */
#define MO_PLATFORM_X64_INTERRUPT_NMI_INTERRUPT 2
/**
 * @brief Breakpoint (#BP)
 */
#define MO_PLATFORM_X64_INTERRUPT_BREAKPOINT 3
/**
 * @brief Overflow (#OF)
 */
#define MO_PLATFORM_X64_INTERRUPT_OVERFLOW 4
/**
 * @brief BOUND Range Exceeded (#BR)
 */
#define MO_PLATFORM_X64_INTERRUPT_BOUND_RANGE_EXCEEDED 5
/**
 * @brief Invalid Opcode (Undefined Opcode) (#UD)
 */
#define MO_PLATFORM_X64_INTERRUPT_INVALID_OPCODE 6
/**
 * @brief Device Not Available (No Math Coprocessor) (#NM)
 */
#define MO_PLATFORM_X64_INTERRUPT_DEVICE_NOT_AVAILABLE 7
/**
 * @brief Double Fault (#DF)
 */
#define MO_PLATFORM_X64_INTERRUPT_DOUBLE_FAULT 8
/**
 * @brief Invalid TSS (#TS)
 */
#define MO_PLATFORM_X64_INTERRUPT_INVALID_TSS 10
/**
 * @brief Segment Not Present (#NP)
 */
#define MO_PLATFORM_X64_INTERRUPT_SEGMENT_NOT_PRESENT 11
/**
 * @brief Stack-Segment Fault (#SS)
 */
#define MO_PLATFORM_X64_INTERRUPT_STACK_SEGMENT_FAULT 12
/**
 * @brief General Protection (#GP)
 */
#define MO_PLATFORM_X64_INTERRUPT_GENERAL_PROTECTION 13
/**
 * @brief Page Fault (#PF)
 */
#define MO_PLATFORM_X64_INTERRUPT_PAGE_FAULT 14
/**
 * @brief x87 FPU Floating-Point Error (Math Fault) (#MF)
 */
#define MO_PLATFORM_X64_INTERRUPT_FPU_FLOATING_POINT_ERROR 16
/**
 * @brief Alignment Check (#AC)
 */
#define MO_PLATFORM_X64_INTERRUPT_ALIGNMENT_CHECK 17
/**
 * @brief Machine Check (#MC)
 */
#define MO_PLATFORM_X64_INTERRUPT_MACHINE_CHECK 18
/**
 * @brief SIMD Floating-Point Exception (#XM)
 */
#define MO_PLATFORM_X64_INTERRUPT_SIMD_FLOATING_POINT_EXCEPTION 19
/**
 * @brief Virtualization Exception (#VE)
 */
#define MO_PLATFORM_X64_INTERRUPT_VIRTUALIZATION_EXCEPTION 20
/**
 * @brief Control Protection Exception (#CP)
 */
#define MO_PLATFORM_X64_INTERRUPT_CONTROL_PROTECTION_EXCEPTION 21
/**
 * @brief Hypervisor Injection Exception (#HV)
 */
#define MO_PLATFORM_X64_INTERRUPT_HYPERVISOR_INJECTION_EXCEPTION 28
/**
 * @brief VMM Communication Exception (#VC)
 */
#define MO_PLATFORM_X64_INTERRUPT_VMM_COMMUNICATION_EXCEPTION 29
/**
 * @brief Security Exception (#SX)
 */
#define MO_PLATFORM_X64_INTERRUPT_SECURITY_EXCEPTION 30

#endif // !MO_PLATFORM_X64_INTERRUPT_TYPES_DEFINED

/**
 * @brief The FXSAVE area for x64 architecture.
 * @remark Hardware requires 16-byte alignment for FXSAVE and FXRSTOR, while
 *         MO_DECLSPEC_ALIGN(16) is intentionally omitted here to match the
 *         stack layout of MO_PLATFORM_X64_INTERRUPT_CONTEXT.
 *         For more information, see these references:
 *         - Intel(R) 64 and IA-32 Architectures Software Developer's Manual
 *           (December 2023)
 *             Volume 1: Basic Architecture
 *               Section 10.5.1 FXSAVE Area
 *                 Table 10-2. Format of an FXSAVE Area
 */
typedef struct _MO_PLATFORM_X64_FXSAVE_AREA
{
    MO_UINT16 Fcw;
    MO_UINT16 Fsw;
    MO_UINT8 Ftw;
    MO_UINT8 Reserved0;
    MO_UINT16 Fop;
    MO_UINT64 FpuIp;
    MO_UINT64 FpuDp;
    MO_UINT32 MxCsr;
    MO_UINT32 MxCsrMask;
    MO_UINT8 St0Mm0[10];
    MO_UINT8 Reserved1[6];
    MO_UINT8 St1Mm1[10];
    MO_UINT8 Reserved2[6];
    MO_UINT8 St2Mm2[10];
    MO_UINT8 Reserved3[6];
    MO_UINT8 St3Mm3[10];
    MO_UINT8 Reserved4[6];
    MO_UINT8 St4Mm4[10];
    MO_UINT8 Reserved5[6];
    MO_UINT8 St5Mm5[10];
    MO_UINT8 Reserved6[6];
    MO_UINT8 St6Mm6[10];
    MO_UINT8 Reserved7[6];
    MO_UINT8 St7Mm7[10];
    MO_UINT8 Reserved8[6];
    MO_UINT8 Xmm0[16];
    MO_UINT8 Xmm1[16];
    MO_UINT8 Xmm2[16];
    MO_UINT8 Xmm3[16];
    MO_UINT8 Xmm4[16];
    MO_UINT8 Xmm5[16];
    MO_UINT8 Xmm6[16];
    MO_UINT8 Xmm7[16];
    MO_UINT8 Xmm8[16];
    MO_UINT8 Xmm9[16];
    MO_UINT8 Xmm10[16];
    MO_UINT8 Xmm11[16];
    MO_UINT8 Xmm12[16];
    MO_UINT8 Xmm13[16];
    MO_UINT8 Xmm14[16];
    MO_UINT8 Xmm15[16];
    MO_UINT8 Reserved9[96];
} MO_PLATFORM_X64_FXSAVE_AREA, *PMO_PLATFORM_X64_FXSAVE_AREA;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_FXSAVE_AREA) == 512);

#ifdef _MSC_VER
#if (_MSC_VER >= 1200)
#pragma warning(pop)
#else
#pragma warning(default:4201) // nameless struct/union
#endif
#endif

/**
 * @brief Inserts a PAUSE instruction to improve the performance of spin-wait
 *        loops.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformPause(MO_VOID);

/**
 * @brief Halts the current processor until the next external interrupt arrives.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformHalt(MO_VOID);

/**
 * @brief Triggers a breakpoint exception.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformDebugBreak(MO_VOID);

/**
 * @brief The result of the CPUID instruction for x64 architecture.
 */
typedef struct _MO_PLATFORM_X64_CPUID_RESULT
{
    MO_UINT32 Eax;
    MO_UINT32 Ebx;
    MO_UINT32 Ecx;
    MO_UINT32 Edx;
} MO_PLATFORM_X64_CPUID_RESULT, *PMO_PLATFORM_X64_CPUID_RESULT;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_CPUID_RESULT) == 16);

/**
 * @brief Reads the result of the CPUID instruction for the specified index.
 * @param Result A pointer to the structure that receives the result of the
 *               CPUID instruction.
 * @param Index The index of the CPUID instruction to read.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformReadCpuid(
    _Mo_Out_ PMO_PLATFORM_X64_CPUID_RESULT Result,
    _Mo_In_ MO_UINT32 Index);

/**
 * @brief Reads the value of the specified Model-Specific Register (MSR).
 * @param Index The index of the MSR to read.
 * @return The value of the specified MSR.
 */
MO_EXTERN_C MO_UINT64 MOAPI MoPlatformReadMsr(
    _Mo_In_ MO_UINT32 Index);

/**
 * @brief Writes a value to the specified Model-Specific Register (MSR).
 * @param Index The index of the MSR to write.
 * @param Value The value to write to the MSR.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformWriteMsr(
    _Mo_In_ MO_UINT32 Index,
    _Mo_In_ MO_UINT64 Value);

/**
 * @brief Reads the value of the CR3 register.
 * @return The value of the CR3 register.
 */
MO_EXTERN_C MO_UINT64 MOAPI MoPlatformReadCr3(MO_VOID);

/**
 * @brief Writes a value to the CR3 register.
 * @param Value The value to write to the CR3 register.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformWriteCr3(
    _Mo_In_ MO_UINT64 Value);

/**
 * @brief Loads the Interrupt Descriptor Table (IDT) with the specified
 *        descriptor.
 * @param Descriptor A pointer to the pseudo-descriptor that contains the base
 *                   address and limit of the IDT.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformLoadInterruptDescriptorTable(
    _Mo_In_ PMO_PLATFORM_X64_PSEUDO_DESCRIPTOR Descriptor);

/**
 * @brief Reads an 8-bit value from the specified I/O port.
 * @param Port The I/O port to read from.
 * @return The 8-bit value read from the specified I/O port.
 */
MO_EXTERN_C MO_UINT8 MOAPI MoPlatformReadIoPort8(
    _Mo_In_ MO_UINT16 Port);

/**
 * @brief Reads a 16-bit value from the specified I/O port.
 * @param Port The I/O port to read from.
 * @return The 16-bit value read from the specified I/O port.
 */
MO_EXTERN_C MO_UINT16 MOAPI MoPlatformReadIoPort16(
    _Mo_In_ MO_UINT16 Port);

/**
 * @brief Reads a 32-bit value from the specified I/O port.
 * @param Port The I/O port to read from.
 * @return The 32-bit value read from the specified I/O port.
 */
MO_EXTERN_C MO_UINT32 MOAPI MoPlatformReadIoPort32(
    _Mo_In_ MO_UINT16 Port);

/**
 * @brief Writes an 8-bit value to the specified I/O port.
 * @param Port The I/O port to write to.
 * @param Value The 8-bit value to write to the specified I/O port.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformWriteIoPort8(
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT8 Value);

/**
 * @brief Writes a 16-bit value to the specified I/O port.
 * @param Port The I/O port to write to.
 * @param Value The 16-bit value to write to the specified I/O port.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformWriteIoPort16(
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT16 Value);

/**
 * @brief Writes a 32-bit value to the specified I/O port.
 * @param Port The I/O port to write to.
 * @param Value The 32-bit value to write to the specified I/O port.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformWriteIoPort32(
    _Mo_In_ MO_UINT16 Port,
    _Mo_In_ MO_UINT32 Value);

/**
 * @brief Disables interrupts on the current processor.
 * @remarks Implemented in the assembly parts.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformDisableInterrupts(MO_VOID);

/**
 * @brief Enables interrupts on the current processor.
 * @remarks Implemented in the assembly parts.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformEnableInterrupts(MO_VOID);

/**
 * @brief Loads the Global Descriptor Table (GDT) with the specified descriptor.
 * @param Descriptor A pointer to the pseudo-descriptor that contains the base
 *                   address and limit of the GDT.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformLoadGlobalDescriptorTable(
    _Mo_In_ PMO_PLATFORM_X64_PSEUDO_DESCRIPTOR Descriptor);

/**
 * @brief Sets the code segment selector to the specified segment selector.
 * @param CodeSelector The code segment selector.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetCodeSegmentSelector(
    _Mo_In_ MO_UINT16 CodeSelector);

/**
 * @brief Sets the data segment selectors to the specified segment selector.
 * @param DataSelector The data segment selector.
 * @remarks Loading FS and GS selectors resets the hidden base addresses in
 *          IA32_FS_BASE and IA32_GS_BASE MSRs to the descriptor base address.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetDataSegmentSelectors(
    _Mo_In_ MO_UINT16 DataSelector);

/**
 * @brief Registers a new Task State Segment (TSS) for task switching.
 * @param TssSelector The TSS segment selector.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformLoadTaskRegister(
    _Mo_In_ MO_UINT16 TssSelector);

/**
 * @brief The prototype for the entry point invoked after switching stacks.
 */
typedef MO_VOID(MOAPI* PMO_PLATFORM_X64_STACK_SWITCH_ROUTINE)(MO_VOID);

/**
 * @brief Switches the current stack to a new stack and calls the specified
 *        entry point.
 * @param StackTopAddress The top (high) address of the new stack buffer.
 * @param FunctionAddress The entry point routine to invoke on the new stack.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSwitchToNewStack(
    _Mo_In_ MO_POINTER StackTopAddress,
    _Mo_In_ PMO_PLATFORM_X64_STACK_SWITCH_ROUTINE FunctionAddress);

/**
 * @brief The interrupt for x64 architecture to be hooked.
 */
typedef MO_INTN MO_PLATFORM_X64_INTERRUPT_TYPE;

/**
 * @brief The interrupt context for x64 architecture.
 */
typedef struct _MO_PLATFORM_X64_INTERRUPT_CONTEXT
{
    MO_UINT64 ExceptionData;
    MO_PLATFORM_X64_FXSAVE_AREA FxSaveState;
    MO_UINT64 Dr0;
    MO_UINT64 Dr1;
    MO_UINT64 Dr2;
    MO_UINT64 Dr3;
    MO_UINT64 Dr6;
    MO_UINT64 Dr7;
    MO_UINT64 Cr0;
    MO_UINT64 Cr1; // Reserved
    MO_UINT64 Cr2;
    MO_UINT64 Cr3;
    MO_UINT64 Cr4;
    MO_UINT64 Cr8;
    MO_UINT64 Rflags;
    MO_UINT64 Ldtr;
    MO_UINT64 Tr;
    MO_UINT64 Gdtr[2];
    MO_UINT64 Idtr[2];
    MO_UINT64 Rip;
    MO_UINT64 Gs;
    MO_UINT64 Fs;
    MO_UINT64 Es;
    MO_UINT64 Ds;
    MO_UINT64 Cs;
    MO_UINT64 Ss;
    MO_UINT64 Rdi;
    MO_UINT64 Rsi;
    MO_UINT64 Rbp;
    MO_UINT64 Rsp;
    MO_UINT64 Rbx;
    MO_UINT64 Rdx;
    MO_UINT64 Rcx;
    MO_UINT64 Rax;
    MO_UINT64 R8;
    MO_UINT64 R9;
    MO_UINT64 R10;
    MO_UINT64 R11;
    MO_UINT64 R12;
    MO_UINT64 R13;
    MO_UINT64 R14;
    MO_UINT64 R15;
} MO_PLATFORM_X64_INTERRUPT_CONTEXT, *PMO_PLATFORM_X64_INTERRUPT_CONTEXT;
MO_C_STATIC_ASSERT(sizeof(MO_PLATFORM_X64_INTERRUPT_CONTEXT) == 856);

/**
 * @brief The prototype for x64 interrupt handler.
 * @param InterruptType The type of the interrupt.
 * @param InterruptContext The context of the interrupt.
 */
typedef MO_VOID(MOAPI* PMO_PLATFORM_X64_INTERRUPT_HANDLER)(
    _Mo_In_ MO_PLATFORM_X64_INTERRUPT_TYPE InterruptType,
    _Mo_In_ PMO_PLATFORM_X64_INTERRUPT_CONTEXT InterruptContext);

/**
 * @brief The interrupt handler table for x64 architecture.
 * @remark The length of the pointed interrupt handler table must be 256
 *         entries.
 */
MO_EXTERN_C PMO_PLATFORM_X64_INTERRUPT_HANDLER* MoPlatformInterruptHandlerTable;

/**
 * @brief The interrupt descriptor table handlers for x64 architecture. Because
 *        each entry must be no more than 8 bytes and must be 8-byte aligned,
 *        which allows the C code to compute the address of each interrupt as
 *        &MoPlatformInterruptDescriptorTableHandlers[Interrupt] directly.
 */
MO_EXTERN_C MO_UINT64 MoPlatformInterruptDescriptorTableHandlers[256];

/**
 * @brief Set the Base value for the specific 64-Bit Segment Descriptor.
 * @param Descriptor The pointer to a 64-Bit Segment Descriptor.
 * @param Base The Base value.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetSegmentDescriptorBase(
    _Mo_Out_ PMO_PLATFORM_X64_SEGMENT_DESCRIPTOR Descriptor,
    _Mo_In_ MO_UINT32 Base);

/**
 * @brief Set the Limit value for the specific 64-Bit Segment Descriptor.
 * @param Descriptor The pointer to a 64-Bit Segment Descriptor.
 * @param Limit The Limit value which should be 20-Bit.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetSegmentDescriptorLimit(
    _Mo_Out_ PMO_PLATFORM_X64_SEGMENT_DESCRIPTOR Descriptor,
    _Mo_In_ MO_UINT32 Limit);

/**
 * @brief Set the Base value for the specific 64-Bit System Segment Descriptor.
 * @param Descriptor The pointer to a 64-Bit System Segment Descriptor.
 * @param Base The Base value.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetSystemSegmentDescriptorBase(
    _Mo_Out_ PMO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR Descriptor,
    _Mo_In_ MO_UINT64 Base);

/**
 * @brief Set the Limit value for the specific 64-Bit System Segment Descriptor.
 * @param Descriptor The pointer to a 64-Bit System Segment Descriptor.
 * @param Limit The Limit value which should be 20-Bit.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetSystemSegmentDescriptorLimit(
    _Mo_Out_ PMO_PLATFORM_X64_SYSTEM_SEGMENT_DESCRIPTOR Descriptor,
    _Mo_In_ MO_UINT32 Limit);

/**
 * @brief Set the Offset value for the specific 64-Bit IDT Gate Descriptor.
 * @param Descriptor The pointer to a 64-Bit IDT Gate Descriptor.
 * @param Offset The Offset value.
 */
MO_EXTERN_C MO_VOID MOAPI MoPlatformSetIdtGateDescriptorOffset(
    _Mo_Out_ PMO_PLATFORM_X64_IDT_GATE_DESCRIPTOR Descriptor,
    _Mo_In_ MO_UINT64 Offset);

/**
 * @brief The COM1 serial port I/O port base address for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_COM1 0x03F8
/**
 * @brief The COM2 serial port I/O port base address for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_COM2 0x02F8
/**
 * @brief The COM3 serial port I/O port base address for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_COM3 0x03E8
/**
 * @brief The COM4 serial port I/O port base address for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_COM4 0x02E8

/**
 * @brief The Receive Buffer Register (RBR) (Read Only) offset for the serial
 *        port for x64 PC platform when Divisor Latch Access Bit (DLAB) in Line
 *        Control Register (LCR) is cleared.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_RBR_OFFSET 0x00
/**
 * @brief The Transmit Holding Register (THR) (Write Only) offset for the serial
 *        port for x64 PC platform when Divisor Latch Access Bit (DLAB) in Line
 *        Control Register (LCR) is cleared.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_THR_OFFSET 0x00
/**
 * @brief The Divisor Latch (Least Significant Byte (LS)) (DLL) Register offset
 *        for the serial port for x64 PC platform when Divisor Latch Access Bit
 *        (DLAB) in Line Control Register (LCR) is set.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_DLL_OFFSET 0x00
/**
 * @brief The Interrupt Enable Register (IER) offset for the serial port for x64
 *        PC platform when Divisor Latch Access Bit (DLAB) in Line Control
 *        Register (LCR) is cleared.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_IER_OFFSET 0x01
/**
 * @brief The Divisor Latch (Most Significant Byte (MS)) (DLM) Register offset
 *        for the serial port for x64 PC platform when Divisor Latch Access Bit
 *        (DLAB) in Line Control Register (LCR) is set.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_DLM_OFFSET 0x01
/**
 * @brief The Interrupt Identification Register (IIR) (Read Only) offset for the
 *        serial port for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_IIR_OFFSET 0x02
/**
 * @brief The FIFO Control Register (FCR) (Write Only) offset for the serial port
 *        for x64 PC platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_FCR_OFFSET 0x02
/**
 * @brief The Line Control Register (LCR) offset for the serial port for x64 PC
 *        platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_LCR_OFFSET 0x03
/**
 * @brief The MODEM Control Register (MCR) offset for the serial port for x64 PC
 *        platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_MCR_OFFSET 0x04
/**
 * @brief The Line Status Register (LSR) offset for the serial port for x64 PC
 *        platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_LSR_OFFSET 0x05
/**
 * @brief The MODEM Status Register (MSR) offset for the serial port for x64 PC
 *        platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_MSR_OFFSET 0x06
/**
 * @brief The Scratch Register (SCR) offset for the serial port for x64 PC
 *        platform.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_SCR_OFFSET 0x07

/**
 * @brief The standard baud base for the serial port for x64 PC platform.
 * @remark The divisor value that is set in the Divisor Latch registers
 *         (Divisor Latch Least (DLL) and Divisor Latch Most (DLM)) for the
 *         desired baud can be calculated by the following formula:
 *         Divisor = Frequency / (16 * Baud) = (Frequency / 16) / Baud
 *         The standard frequency for the serial port is 1.8432 MHz a.k.a.
 *         1843200 Hz. So, the standard baud base is 1843200 / 16 = 115200,
 *         which can be used to simply calculate the divisor value. For example,
 *         if the desired baud is 9600, the divisor value should be
 *         MO_PLATFORM_X64_SERIAL_PORT_BAUD_BASE / 9600 = 115200 / 9600 = 12.
 */
#define MO_PLATFORM_X64_SERIAL_PORT_BAUD_BASE 115200

/**
 * @brief The definition of the serial port registers for x64 PC platform.
 */
typedef union _MO_PLATFORM_X64_SERIAL_PORT_REGISTER
{
    /**
     * @brief The raw 8-bit value of the serial port register.
     * @remarks This member can be used to:
     *          - Initialize the entire union by setting it to zero.
     *          - Transfer register values through the 8-bit I/O port functions.
     *          - Represent the complete 8-bit values of the following registers
     *            without bit-field interpretation:
     *            - Receive Buffer Register (RBR) (Read Only): The data received
     *              from the serial port.
     *            - Transmit Holding Register (THR) (Write Only): The data to be
     *              transmitted to the serial port.
     *            - Divisor Latch (Least Significant Byte (LS)) (DLL) Register:
     *              The least significant byte of the divisor value for the
     *              desired baud.
     *            - Divisor Latch (Most Significant Byte (MS)) (DLM) Register:
     *              The most significant byte of the divisor value for the
     *              desired baud.
     *            - Scratch Register (SCR): This register performs no function
     *              in the UART. Any value can be written by the host to this
     *              location and read by the host later on.
     */
    MO_UINT8 RawData;
    /**
     * @brief Interrupt Enable Register (IER)
     */
    struct
    {
        /**
         * @brief Enable Received Data Available Interrupt (ERBFI)
         */
        MO_UINT8 ERBFI : 1;
        /**
         * @brief Enable Transmitter Holding Register Empty Interrupt (ETBEI)
         */
        MO_UINT8 ETBEI : 1;
        /**
         * @brief Enable Receiver Line Status Interrupt (ELSI)
         */
        MO_UINT8 ELSI : 1;
        /**
         * @brief Enable MODEM Status Interrupt (EDSSI)
         */
        MO_UINT8 EDSSI : 1;
        /**
         * @brief Reserved
         */
        MO_UINT8 Reserved : 4;
    } IER;
    /**
     * @brief Interrupt Identification Register (IIR) (Read Only)
     */
    struct
    {
        /**
         * @brief Interrupt Pending
         * @remark 0 = At least one interrupt is pending
         *         1 = No interrupts are pending
         */
        MO_UINT8 Pending : 1;
        /**
         * @brief Interrupt ID Bits
         * @remark 0 = MODEM Status (-CTS, -DSR, -RI, -DCD)
         *         1 = Transmitter Holding Register Empty (THRE)
         *         2 = Received Data Available
         *         3 = Receiver Line Status (OE, PE, FE, BI)
         *         6 = Character Timeout Indication (N/A on 8250/16450 UART)
         */
        MO_UINT8 ID : 3;
        /**
         * @brief Reserved
         */
        MO_UINT8 Reserved : 2;
        /**
         * @brief FIFOs Enabled
         * @remark 0 = FIFO disabled, 3 = FIFO enabled
         *         On the 8250/16450 UART, this bit is zero.
         */
        MO_UINT8 FifosEnabled : 2;
    } IIR;
    /**
     * @brief FIFO Control Register (FCR) (Write Only)
     */
    struct
    {
        /**
         * @brief FIFO Enable
         */
        MO_UINT8 Enable : 1;
        /**
         * @brief Receiver FIFO Reset
         */
        MO_UINT8 ReceiverReset : 1;
        /**
         * @brief Transmit FIFO Reset
         */
        MO_UINT8 TransmitReset : 1;
        /**
         * @brief DMA Mode Select
         */
        MO_UINT8 DmaModeSelect : 1;
        /**
         * @brief Reserved
         */
        MO_UINT8 Reserved : 2;
        /**
         * @brief Receiver Trigger Level
         * @remark 0 = 1 byte, 1 = 4 bytes, 2 = 8 bytes, 3 = 14 bytes
         */
        MO_UINT8 ReceiveTrigger : 2;
    } FCR;
    /**
     * @brief Line Control Register (LCR)
     */
    struct
    {
        /**
         * @brief Word Length Select Bits (WLS)
         * @remark 0 = 5 bits, 1 = 6 bits, 2 = 7 bits, 3 = 8 bits
         */
        MO_UINT8 WLS : 2;
        /**
         * @brief Number of Stop Bits (STB)
         */
        MO_UINT8 STB : 1;
        /**
         * @brief Parity Enable (PEN)
         */
        MO_UINT8 PEN : 1;
        /**
         * @brief Even Parity Select (EPS)
         */
        MO_UINT8 EPS : 1;
        /**
         * @brief Stick Parity
         */
        MO_UINT8 StickParity : 1;
        /**
         * @brief Set Break
         */
        MO_UINT8 SetBreak : 1;
        /**
         * @brief Divisor Latch Access Bit (DLAB)
         */
        MO_UINT8 DLAB : 1;
    } LCR;
    /**
     * @brief MODEM Control Register (MCR)
     */
    struct
    {
        /**
         * @brief Data Terminal Ready (DTR)
         */
        MO_UINT8 DTR : 1;
        /**
         * @brief Request To Send (RTS)
         */
        MO_UINT8 RTS : 1;
        /**
         * @brief Output 1 (OUT1)
         */
        MO_UINT8 OUT1 : 1;
        /**
         * @brief Output 2 (OUT2)
         */
        MO_UINT8 OUT2 : 1;
        /**
         * @brief Loopback Mode
         */
        MO_UINT8 Loop : 1;
        /**
         * @brief Reserved
         */
        MO_UINT8 Reserved : 3;
    } MCR;
    /**
     * @brief Line Status Register (LSR)
     */
    struct
    {
        /**
         * @brief Data Ready (DR)
         */
        MO_UINT8 DR : 1;
        /**
         * @brief Overrun Error (OE)
         */
        MO_UINT8 OE : 1;
        /**
         * @brief Parity Error (PE)
         */
        MO_UINT8 PE : 1;
        /**
         * @brief Framing Error (FE)
         */
        MO_UINT8 FE : 1;
        /**
         * @brief Break Interrupt (BI)
         */
        MO_UINT8 BI : 1;
        /**
         * @brief Transmitter Holding Register Empty (THRE)
         */
        MO_UINT8 THRE : 1;
        /**
         * @brief Transmitter Empty (TEMT)
         */
        MO_UINT8 TEMT : 1;
        /**
         * @brief Error in Received FIFO
         * @remark On the 8250/16450 UART, this bit is zero.
         */
        MO_UINT8 ErrorInReceivedFifo : 1;
    } LSR;
    /**
     * @brief MODEM Status Register (MSR)
     */
    struct
    {
        /**
         * @brief Delta Clear To Send (DCTS)
         */
        MO_UINT8 DCTS : 1;
        /**
         * @brief Delta Data Set Ready (DDSR)
         */
        MO_UINT8 DDSR : 1;
        /**
         * @brief Trailing Edge of Ring Indicator (TERI)
         */
        MO_UINT8 TERI : 1;
        /**
         * @brief Delta Data Carrier Detect (DDCD)
         */
        MO_UINT8 DDCD : 1;
        /**
         * @brief Clear To Send (CTS)
         */
        MO_UINT8 CTS : 1;
        /**
         * @brief Data Set Ready (DSR)
         */
        MO_UINT8 DSR : 1;
        /**
         * @brief Ring Indicator (RI)
         */
        MO_UINT8 RI : 1;
        /**
         * @brief Data Carrier Detect (DCD)
         */
        MO_UINT8 DCD : 1;
    } MSR;
} MO_PLATFORM_X64_SERIAL_PORT_REGISTER, *PMO_PLATFORM_X64_SERIAL_PORT_REGISTER;
MO_C_STATIC_ASSERT(
    sizeof(MO_PLATFORM_X64_SERIAL_PORT_REGISTER) == sizeof(MO_UINT8));

/**
 * @brief Initializes the specified serial port for polling-mode communication.
 * @param Base The I/O port base address of the serial port. This parameter must
 *             be one of the supported COM port base address constants.
 * @param Baud The desired baud. This parameter must be non-zero and must not
 *             exceed MO_PLATFORM_X64_SERIAL_PORT_BAUD_BASE.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 * @remarks The serial port is configured for 8 data bits, one stop bit, no
 *          parity, enabled FIFO, and disabled interrupts. Data Terminal Ready
 *          (DTR) and Request To Send (RTS) are enabled. The baud divisor is
 *          rounded to the nearest representable integer value.
 */
MO_EXTERN_C MO_RESULT MOAPI MoPlatformSerialPortInitialize(
    _Mo_In_ MO_UINT16 Base,
    _Mo_In_ MO_UINT32 Baud);

/**
 * @brief Attempts to read one byte from the specified serial port without
 *        blocking.
 * @param Base The I/O port base address of the serial port. This parameter must
 *             be one of the supported COM port base address constants.
 * @param Data The non-null pointer that receives the byte read from the serial
 *             port.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 * @remarks If no data is available, the function returns
 *          MO_RESULT_ERROR_PENDING and does not modify Data.
 */
MO_EXTERN_C MO_RESULT MOAPI MoPlatformSerialPortTryRead(
    _Mo_In_ MO_UINT16 Base,
    _Mo_Out_ PMO_UINT8 Data);

/**
 * @brief Reads one byte from the specified serial port.
 * @param Base The I/O port base address of the serial port. This parameter must
 *             be one of the supported COM port base address constants.
 * @param Data The non-null pointer that receives the byte read from the serial
 *             port.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 * @remarks This function uses polling and blocks until data becomes available.
 */
MO_EXTERN_C MO_RESULT MOAPI MoPlatformSerialPortRead(
    _Mo_In_ MO_UINT16 Base,
    _Mo_Out_ PMO_UINT8 Data);

/**
 * @brief Writes one byte to the specified serial port.
 * @param Base The I/O port base address of the serial port. This parameter must
 *             be one of the supported COM port base address constants.
 * @param Data The byte to be written to the serial port.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 * @remarks This function uses polling and blocks until the transmitter is ready
 *          to accept the byte.
 */
MO_EXTERN_C MO_RESULT MOAPI MoPlatformSerialPortWrite(
    _Mo_In_ MO_UINT16 Base,
    _Mo_In_ MO_UINT8 Data);

#endif // !MOBILITY_PLATFORM_X64
