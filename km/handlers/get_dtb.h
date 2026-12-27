#pragma once
#include "../stdafx.h"
#include "../memory.h"

namespace ioctl_mem {

    inline NTSTATUS get_dtb_handler( PMEM_REQUEST req, ULONG* info ) {
        req->value = memory::get_dtb( req->pid );
        *info = sizeof( MEM_REQUEST );
        return STATUS_SUCCESS;
    }

}
