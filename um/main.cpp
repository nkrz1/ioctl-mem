#include <windows.h>
#include <winioctl.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/mem_ipc.h"

static ULONG find_pid_by_name( const char* name ) {
    HANDLE snap = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
    if ( snap == INVALID_HANDLE_VALUE ) return 0;

    PROCESSENTRY32 entry = {};
    entry.dwSize = sizeof( entry );
    ULONG pid = 0;

    if ( Process32First( snap, &entry ) ) {
        do {
            if ( _stricmp( entry.szExeFile, name ) == 0 ) {
                pid = entry.th32ProcessID;
                break;
            }
        } while ( Process32Next( snap, &entry ) );
    }

    CloseHandle( snap );
    return pid;
}

static ULONG resolve_pid( const char* arg ) {
    bool is_number = arg[ 0 ] != 0;
    for ( int i = 0; arg[ i ]; i++ ) {
        if ( arg[ i ] < '0' || arg[ i ] > '9' ) {
            is_number = false;
            break;
        }
    }
    if ( is_number ) return ( ULONG )strtoul( arg, nullptr, 10 );
    return find_pid_by_name( arg );
}

static HANDLE open_device() {
    return CreateFileA( MEM_DOS_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
}

static bool send_request( HANDLE device, DWORD ioctl, MEM_REQUEST* req ) {
    DWORD returned = 0;
    return DeviceIoControl( device, ioctl, req, sizeof( MEM_REQUEST ), req, sizeof( MEM_REQUEST ), &returned, nullptr ) != 0;
}

static bool query_base( HANDLE device, ULONG pid, ULONGLONG* base ) {
    MEM_REQUEST req = {};
    req.pid = pid;
    if ( !send_request( device, IOCTL_MEM_GET_BASE, &req ) ) return false;
    *base = req.value;
    return true;
}

static bool query_dtb( HANDLE device, ULONG pid, ULONGLONG* dtb ) {
    MEM_REQUEST req = {};
    req.pid = pid;
    if ( !send_request( device, IOCTL_MEM_GET_DTB, &req ) ) return false;
    *dtb = req.value;
    return true;
}

static bool read_memory( HANDLE device, ULONG pid, ULONGLONG address, ULONG size, MEM_REQUEST* out ) {
    MEM_REQUEST req = {};
    req.pid = pid;
    req.address = address;
    req.size = size;
    if ( !send_request( device, IOCTL_MEM_READ, &req ) ) return false;
    *out = req;
    return true;
}

static bool write_memory( HANDLE device, ULONG pid, ULONGLONG address, const UCHAR* data, ULONG size, ULONGLONG* written ) {
    MEM_REQUEST req = {};
    req.pid = pid;
    req.address = address;
    req.size = size;
    memcpy( req.data, data, size );
    if ( !send_request( device, IOCTL_MEM_WRITE, &req ) ) return false;
    *written = req.value;
    return true;
}

static bool query_test_page( HANDLE device, ULONGLONG* phys ) {
    MEM_REQUEST req = {};
    if ( !send_request( device, IOCTL_MEM_TEST_PAGE, &req ) ) return false;
    *phys = req.value;
    return true;
}

static bool read_phys( HANDLE device, ULONGLONG phys, ULONG size, MEM_REQUEST* out ) {
    MEM_REQUEST req = {};
    req.address = phys;
    req.size = size;
    if ( !send_request( device, IOCTL_MEM_READ_PHYS, &req ) ) return false;
    *out = req;
    return true;
}

static bool write_phys( HANDLE device, ULONGLONG phys, const UCHAR* data, ULONG size, ULONGLONG* written ) {
    MEM_REQUEST req = {};
    req.address = phys;
    req.size = size;
    memcpy( req.data, data, size );
    if ( !send_request( device, IOCTL_MEM_WRITE_PHYS, &req ) ) return false;
    *written = req.value;
    return true;
}

static void hexdump( const UCHAR* data, ULONG size ) {
    for ( ULONG i = 0; i < size; i++ ) {
        if ( i % 16 == 0 ) printf( "  %04X:", i );
        printf( " %02X", data[ i ] );
        if ( i % 16 == 15 || i == size - 1 ) printf( "\n" );
    }
}

static void print_base( HANDLE device, ULONG pid ) {
    ULONGLONG base = 0;

    if ( query_base( device, pid, &base ) )
        printf( "pid=%lu base=0x%llX\n", pid, base );
    else
        printf( "[-] get base failed (%lu)\n", GetLastError() );
}

static void print_dtb( HANDLE device, ULONG pid ) {
    ULONGLONG dtb = 0;

    if ( query_dtb( device, pid, &dtb ) )
        printf( "pid=%lu dtb=0x%llX\n", pid, dtb );
    else
        printf( "[-] get dtb failed (%lu)\n", GetLastError() );
}

static void print_read( HANDLE device, ULONG pid, ULONGLONG address, ULONG size ) {
    MEM_REQUEST req = {};

    if ( read_memory( device, pid, address, size, &req ) && req.value ) {
        printf( "pid=%lu read %llu bytes at 0x%llX:\n", pid, req.value, address );
        hexdump( req.data, ( ULONG )req.value );
    } else {
        printf( "[-] read failed (%lu)\n", GetLastError() );
    }
}

static void do_phys_test( HANDLE device ) {
    ULONGLONG phys = 0;
    if ( !query_test_page( device, &phys ) || !phys ) {
        printf( "[-] get test page failed (%lu)\n", GetLastError() );
        return;
    }

    printf( "test page phys=0x%llX\n", phys );

    const UCHAR pattern[ 16 ] = { 'p', 'h', 'y', 's', '-', 't', 'e', 's', 't', '-', 'o', 'k', 0, 0, 0, 0 };

    ULONGLONG written = 0;
    if ( !write_phys( device, phys, pattern, sizeof( pattern ), &written ) || written != sizeof( pattern ) ) {
        printf( "[-] phys write failed (%lu)\n", GetLastError() );
        return;
    }
    printf( "[+] phys write %llu bytes at 0x%llX\n", written, phys );

    MEM_REQUEST req = {};
    if ( !read_phys( device, phys, 16, &req ) && !req.value ) {
        printf( "[-] phys read failed (%lu)\n", GetLastError() );
        return;
    }
    if ( !req.value ) {
        printf( "[-] phys read failed (%lu)\n", GetLastError() );
        return;
    }

    printf( "[+] phys read %llu bytes at 0x%llX:\n", req.value, phys );
    hexdump( req.data, ( ULONG )req.value );

    if ( req.value >= sizeof( pattern ) && memcmp( req.data, pattern, sizeof( pattern ) ) == 0 )
        printf( "[+] phys read/write ok\n" );
    else
        printf( "[-] phys data mismatch\n" );
}

static void do_read_phys( HANDLE device, int argc, char** argv ) {
    if ( argc < 3 ) {
        printf( "usage: ioctl-mem-um readphys <hex phys> [size]\n" );
        return;
    }

    ULONGLONG phys = _strtoui64( argv[ 2 ], nullptr, 16 );
    ULONG size = argc >= 4 ? ( ULONG )strtoul( argv[ 3 ], nullptr, 10 ) : 64;
    if ( size > MEM_MAX_SIZE ) size = MEM_MAX_SIZE;

    MEM_REQUEST req = {};
    if ( read_phys( device, phys, size, &req ) && req.value ) {
        printf( "phys=0x%llX read %llu bytes:\n", phys, req.value );
        hexdump( req.data, ( ULONG )req.value );
    } else {
        printf( "[-] phys read failed (%lu)\n", GetLastError() );
    }
}

static void do_write_phys( HANDLE device, int argc, char** argv ) {
    if ( argc < 4 ) {
        printf( "usage: ioctl-mem-um writephys <hex phys> <hex byte> [<hex byte>...]\n" );
        return;
    }

    ULONGLONG phys = _strtoui64( argv[ 2 ], nullptr, 16 );

    UCHAR bytes[ MEM_MAX_SIZE ] = {};
    ULONG size = 0;
    for ( int i = 3; i < argc && size < MEM_MAX_SIZE; i++ )
        bytes[ size++ ] = ( UCHAR )strtoul( argv[ i ], nullptr, 16 );

    ULONGLONG written = 0;
    if ( write_phys( device, phys, bytes, size, &written ) && written )
        printf( "phys=0x%llX wrote %llu bytes\n", phys, written );
    else
        printf( "[-] phys write failed (%lu)\n", GetLastError() );
}

static void do_self_test( HANDLE device ) {
    ULONG pid = GetCurrentProcessId();
    ULONGLONG base = 0;

    print_base( device, pid );
    print_dtb( device, pid );

    if ( query_base( device, pid, &base ) && base )
        print_read( device, pid, base, 16 );

    do_phys_test( device );
}

static void do_read( HANDLE device, int argc, char** argv ) {
    if ( argc < 4 ) {
        printf( "usage: ioctl-mem-um read <pid|name> <hex addr> [size]\n" );
        return;
    }

    ULONG pid = resolve_pid( argv[ 2 ] );
    ULONGLONG address = _strtoui64( argv[ 3 ], nullptr, 16 );
    ULONG size = argc >= 5 ? ( ULONG )strtoul( argv[ 4 ], nullptr, 10 ) : 64;
    if ( size > MEM_MAX_SIZE ) size = MEM_MAX_SIZE;

    print_read( device, pid, address, size );
}

static void do_write( HANDLE device, int argc, char** argv ) {
    if ( argc < 5 ) {
        printf( "usage: ioctl-mem-um write <pid|name> <hex addr> <hex byte> [<hex byte>...]\n" );
        return;
    }

    ULONG pid = resolve_pid( argv[ 2 ] );
    ULONGLONG address = _strtoui64( argv[ 3 ], nullptr, 16 );

    UCHAR bytes[ MEM_MAX_SIZE ] = {};
    ULONG size = 0;
    for ( int i = 4; i < argc && size < MEM_MAX_SIZE; i++ )
        bytes[ size++ ] = ( UCHAR )strtoul( argv[ i ], nullptr, 16 );

    ULONGLONG written = 0;
    if ( write_memory( device, pid, address, bytes, size, &written ) && written )
        printf( "pid=%lu wrote %llu bytes at 0x%llX\n", pid, written, address );
    else
        printf( "[-] write failed (%lu)\n", GetLastError() );
}

int main( int argc, char** argv ) {
    HANDLE device = open_device();
    if ( device == INVALID_HANDLE_VALUE ) {
        printf( "[-] open %s failed (%lu) - load the driver first\n", MEM_DOS_NAME, GetLastError() );
        return 1;
    }

    int result = 0;

    if ( argc == 1 ) {
        do_self_test( device );
    } else if ( _stricmp( argv[ 1 ], "read" ) == 0 ) {
        do_read( device, argc, argv );
    } else if ( _stricmp( argv[ 1 ], "write" ) == 0 ) {
        do_write( device, argc, argv );
    } else if ( _stricmp( argv[ 1 ], "readphys" ) == 0 ) {
        do_read_phys( device, argc, argv );
    } else if ( _stricmp( argv[ 1 ], "writephys" ) == 0 ) {
        do_write_phys( device, argc, argv );
    } else {
        ULONG pid = resolve_pid( argv[ 1 ] );
        if ( pid ) {
            print_base( device, pid );
            print_dtb( device, pid );
        } else {
            printf( "[-] process not found: %s\n", argv[ 1 ] );
            result = 1;
        }
    }

    CloseHandle( device );
    return result;
}
