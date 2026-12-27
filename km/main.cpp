#include "stdafx.h"
#include "ioctl.h"

extern "C" {

    VOID UnloadDriver( PDRIVER_OBJECT DriverObject ) {
        UNREFERENCED_PARAMETER( DriverObject );
        memory::free_test_page();
        ioctl_mem::destroy_symlink();
        ioctl_mem::destroy_device();
    }

    NTSTATUS DriverInitialize( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath ) {
        UNREFERENCED_PARAMETER( RegistryPath );

        global::mem::driver_object = DriverObject;

        NTSTATUS status = ioctl_mem::create_device( DriverObject );
        if ( !NT_SUCCESS( status ) ) return status;

        status = ioctl_mem::create_symlink();
        if ( !NT_SUCCESS( status ) ) {
            ioctl_mem::destroy_device();
            return status;
        }

        // one nonpaged page so the client can test physical read and write safely
        memory::alloc_test_page();

        ioctl_mem::setup_dispatch( DriverObject );
        DriverObject->DriverUnload = UnloadDriver;
        return STATUS_SUCCESS;
    }

    NTSTATUS DriverEntry( PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath ) {
        return DriverInitialize( DriverObject, RegistryPath );
    }

}
