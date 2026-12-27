#pragma once
#include "get_base.h"
#include "get_dtb.h"
#include "read.h"
#include "write.h"
#include "read_phys.h"
#include "write_phys.h"
#include "test_page.h"

namespace ioctl_mem {

    typedef NTSTATUS ( *ioctl_fn )( PMEM_REQUEST req, ULONG* info );

    struct ioctl_entry {
        ULONG    code;
        ioctl_fn handler;
    };

    inline ioctl_entry g_ioctls[] = {
        { IOCTL_MEM_GET_BASE,   get_base_handler },
        { IOCTL_MEM_GET_DTB,    get_dtb_handler },
        { IOCTL_MEM_READ,       read_handler },
        { IOCTL_MEM_WRITE,      write_handler },
        { IOCTL_MEM_READ_PHYS,  read_phys_handler },
        { IOCTL_MEM_WRITE_PHYS, write_phys_handler },
        { IOCTL_MEM_TEST_PAGE,  test_page_handler },
    };

    inline ioctl_fn find_handler( ULONG code ) {
        for ( auto& entry : g_ioctls )
            if ( entry.code == code ) return entry.handler;
        return nullptr;
    }

}
