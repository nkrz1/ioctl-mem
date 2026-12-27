#pragma once
#include "../stdafx.h"
#include "../memory.h"

namespace ioctl_mem {

    inline NTSTATUS write_handler( PMEM_REQUEST req, ULONG* info ) {
        if ( req->size > MEM_MAX_SIZE ) return STATUS_INVALID_PARAMETER;

        // copy fails on bad address and returns 0 bytes
        req->value = memory::write( req->pid, req->address, req->data, req->size );
        *info = sizeof( MEM_REQUEST );
        return STATUS_SUCCESS;
    }

}
