#pragma once
#include "../stdafx.h"
#include "../memory.h"

namespace ioctl_mem {

    inline NTSTATUS test_page_handler( PMEM_REQUEST req, ULONG* info ) {
        req->value = memory::get_test_page_phys();
        *info = sizeof( MEM_REQUEST );
        return STATUS_SUCCESS;
    }

}
