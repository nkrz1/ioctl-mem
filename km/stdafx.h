#pragma once

#include <ntifs.h>
#include <ntddk.h>
#include "../common/mem_ipc.h"

#define ALLOC_TAG 'memI'

extern "C" {
    NTSTATUS DriverEntry( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath );
    NTKERNELAPI PVOID PsGetProcessSectionBaseAddress( PEPROCESS Process );
    NTKERNELAPI NTSTATUS MmCopyVirtualMemory( PEPROCESS SourceProcess, PVOID SourceAddress, PEPROCESS TargetProcess, PVOID TargetAddress, SIZE_T BufferSize, KPROCESSOR_MODE PreviousMode, PSIZE_T ReturnSize );
}

namespace global {
    namespace mem {
        inline PDRIVER_OBJECT driver_object = nullptr;
        inline PDEVICE_OBJECT device_object = nullptr;
        inline PUCHAR test_page = nullptr;
    }
}
