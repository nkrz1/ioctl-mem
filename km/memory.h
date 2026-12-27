#pragma once
#include "stdafx.h"
#include <intrin.h>

namespace memory {

    inline PEPROCESS lookup_process( ULONG pid ) {
        if ( !pid ) return nullptr;

        PEPROCESS process = nullptr;
        NTSTATUS status = PsLookupProcessByProcessId( ( HANDLE )( ULONG_PTR )pid, &process );
        if ( !NT_SUCCESS( status ) || !process ) return nullptr;
        return process;
    }

    inline ULONGLONG get_base( ULONG pid ) {
        PEPROCESS process = lookup_process( pid );
        if ( !process ) return 0;

        ULONGLONG base = ( ULONGLONG )PsGetProcessSectionBaseAddress( process );
        ObDereferenceObject( process );
        return base;
    }

    inline ULONGLONG get_dtb( ULONG pid ) {
        PEPROCESS process = lookup_process( pid );
        if ( !process ) return 0;

        KAPC_STATE apc_state;
        KeStackAttachProcess( process, &apc_state );
        ULONGLONG cr3 = __readcr3();
        KeUnstackDetachProcess( &apc_state );

        // fallback when cr3 read returns nothing
        if ( !cr3 ) cr3 = *( ULONGLONG* )( ( UCHAR* )process + 0x28 );

        ObDereferenceObject( process );
        return cr3;
    }

    inline ULONG read( ULONG pid, ULONGLONG address, PVOID buffer, ULONG size ) {
        if ( !address || !buffer || !size ) return 0;

        PEPROCESS process = lookup_process( pid );
        if ( !process ) return 0;

        SIZE_T done = 0;
        NTSTATUS status = MmCopyVirtualMemory( process, ( PVOID )( ULONG_PTR )address, PsGetCurrentProcess(), buffer, size, KernelMode, &done );
        ObDereferenceObject( process );
        return NT_SUCCESS( status ) ? ( ULONG )done : 0;
    }

    inline ULONG write( ULONG pid, ULONGLONG address, PVOID buffer, ULONG size ) {
        if ( !address || !buffer || !size ) return 0;

        PEPROCESS process = lookup_process( pid );
        if ( !process ) return 0;

        SIZE_T done = 0;
        NTSTATUS status = MmCopyVirtualMemory( PsGetCurrentProcess(), buffer, process, ( PVOID )( ULONG_PTR )address, size, KernelMode, &done );
        ObDereferenceObject( process );
        return NT_SUCCESS( status ) ? ( ULONG )done : 0;
    }

    inline bool alloc_test_page() {
        global::mem::test_page = ( PUCHAR )ExAllocatePool2( POOL_FLAG_NON_PAGED, PAGE_SIZE, ALLOC_TAG );
        if ( !global::mem::test_page ) return false;
        RtlZeroMemory( global::mem::test_page, PAGE_SIZE );
        return true;
    }

    inline void free_test_page() {
        if ( !global::mem::test_page ) return;
        ExFreePoolWithTag( global::mem::test_page, ALLOC_TAG );
        global::mem::test_page = nullptr;
    }

    inline ULONGLONG get_test_page_phys() {
        if ( !global::mem::test_page ) return 0;
        return MmGetPhysicalAddress( global::mem::test_page ).QuadPart;
    }

    // map a page aligned window that covers the request
    inline PVOID map_phys( ULONGLONG phys, ULONG size, ULONG* offset ) {
        PHYSICAL_ADDRESS pa;
        *offset = ( ULONG )( phys & 0xFFF );
        pa.QuadPart = phys & ~0xFFFULL;
        return MmMapIoSpaceEx( pa, ( SIZE_T )*offset + size, PAGE_READWRITE );
    }

    inline ULONG read_phys( ULONGLONG phys, PVOID buffer, ULONG size ) {
        if ( !phys || !buffer || !size || size > MEM_MAX_SIZE ) return 0;

        ULONG offset = 0;
        PVOID mapped = map_phys( phys, size, &offset );
        if ( !mapped ) return 0;

        RtlCopyMemory( buffer, ( UCHAR* )mapped + offset, size );
        MmUnmapIoSpace( mapped, ( SIZE_T )offset + size );
        return size;
    }

    inline ULONG write_phys( ULONGLONG phys, PVOID buffer, ULONG size ) {
        if ( !phys || !buffer || !size || size > MEM_MAX_SIZE ) return 0;

        ULONG offset = 0;
        PVOID mapped = map_phys( phys, size, &offset );
        if ( !mapped ) return 0;

        RtlCopyMemory( ( UCHAR* )mapped + offset, buffer, size );
        MmUnmapIoSpace( mapped, ( SIZE_T )offset + size );
        return size;
    }

}
