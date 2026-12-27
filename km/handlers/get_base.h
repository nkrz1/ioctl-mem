#pragma once
#include "../stdafx.h"
#include "../memory.h"

namespace ioctl_mem {

    inline NTSTATUS get_base_handler( PMEM_REQUEST req, ULONG* info ) {
        req->value = memory::get_base( req->pid );
        *info = sizeof( MEM_REQUEST );
        return STATUS_SUCCESS;
    }

}
