#pragma once
#include "../stdafx.h"
#include "../memory.h"

namespace ioctl_mem {

    inline NTSTATUS write_phys_handler( PMEM_REQUEST req, ULONG* info ) {
        if ( req->size > MEM_MAX_SIZE ) return STATUS_INVALID_PARAMETER;

        // map fails on a bad physical address and returns 0 bytes
        req->value = memory::write_phys( req->address, req->data, req->size );
        *info = sizeof( MEM_REQUEST );
        return STATUS_SUCCESS;
    }

}
