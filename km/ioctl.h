#pragma once
#include "stdafx.h"
#include "handlers/handlers.h"

namespace ioctl_mem {

    inline void complete_irp( PIRP Irp, NTSTATUS status, ULONG info ) {
        Irp->IoStatus.Status      = status;
        Irp->IoStatus.Information = info;
        IofCompleteRequest( Irp, IO_NO_INCREMENT );
    }

    inline bool is_valid_request( PIO_STACK_LOCATION stack, PVOID buffer ) {
        return buffer
            && stack->Parameters.DeviceIoControl.InputBufferLength >= sizeof( MEM_REQUEST )
            && stack->Parameters.DeviceIoControl.OutputBufferLength >= sizeof( MEM_REQUEST );
    }

    inline NTSTATUS handle_device_control( PIRP Irp, PIO_STACK_LOCATION stack ) {
        PVOID buffer = Irp->AssociatedIrp.SystemBuffer;
        if ( !is_valid_request( stack, buffer ) ) {
            complete_irp( Irp, STATUS_BUFFER_TOO_SMALL, 0 );
            return STATUS_BUFFER_TOO_SMALL;
        }

        ULONG info = 0;
        ioctl_fn handler = find_handler( stack->Parameters.DeviceIoControl.IoControlCode );
        NTSTATUS status = handler ? handler( ( PMEM_REQUEST )buffer, &info ) : STATUS_INVALID_DEVICE_REQUEST;
        complete_irp( Irp, status, info );
        return status;
    }

    inline NTSTATUS dispatch( PDEVICE_OBJECT DeviceObject, PIRP Irp ) {
        UNREFERENCED_PARAMETER( DeviceObject );

        PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation( Irp );

        switch ( stack->MajorFunction ) {
        case IRP_MJ_CREATE:
        case IRP_MJ_CLOSE:
            complete_irp( Irp, STATUS_SUCCESS, 0 );
            return STATUS_SUCCESS;

        case IRP_MJ_DEVICE_CONTROL:
            return handle_device_control( Irp, stack );

        default:
            complete_irp( Irp, STATUS_INVALID_DEVICE_REQUEST, 0 );
            return STATUS_INVALID_DEVICE_REQUEST;
        }
    }

    inline NTSTATUS create_device( PDRIVER_OBJECT DriverObject ) {
        UNICODE_STRING device_name;
        RtlInitUnicodeString( &device_name, MEM_DEVICE_NAME );

        PDEVICE_OBJECT device = nullptr;
        NTSTATUS status = IoCreateDevice( DriverObject, 0, &device_name, FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &device );
        if ( !NT_SUCCESS( status ) || !device ) return status;

        device->Flags |= DO_BUFFERED_IO;
        global::mem::device_object = device;
        return STATUS_SUCCESS;
    }

    inline NTSTATUS create_symlink() {
        UNICODE_STRING device_name;
        UNICODE_STRING symlink_name;
        RtlInitUnicodeString( &device_name, MEM_DEVICE_NAME );
        RtlInitUnicodeString( &symlink_name, MEM_SYMLINK_NAME );
        return IoCreateSymbolicLink( &symlink_name, &device_name );
    }

    inline void setup_dispatch( PDRIVER_OBJECT DriverObject ) {
        for ( int i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++ )
            DriverObject->MajorFunction[ i ] = dispatch;
    }

    inline void destroy_symlink() {
        UNICODE_STRING symlink_name;
        RtlInitUnicodeString( &symlink_name, MEM_SYMLINK_NAME );
        IoDeleteSymbolicLink( &symlink_name );
    }

    inline void destroy_device() {
        if ( !global::mem::device_object ) return;
        // delete the device or the symlink stays and points to nothing
        IoDeleteDevice( global::mem::device_object );
        global::mem::device_object = nullptr;
    }

}
