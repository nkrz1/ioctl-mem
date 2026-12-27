# ioctl-mem

A minimal Windows kernel driver and user-mode client that expose process memory access through IOCTL:

- **Get base** - image base address of a process (`PsGetProcessSectionBaseAddress`).
- **Get DTB** - directory table base / CR3 of a process (attach + `__readcr3`, register fallback).
- **Read** - copy memory from a target process into the request buffer (`MmCopyVirtualMemory`).
- **Write** - copy bytes from the request buffer into a target process (`MmCopyVirtualMemory`).
- **Read phys** - copy bytes from a physical address (`MmMapIoSpaceEx`).
- **Write phys** - write bytes to a physical address (`MmMapIoSpaceEx`).
- **Test page** - physical address of one nonpaged page owned by the driver so the client can test physical read and write safely.

## Layout

- `common/mem_ipc.h` - device names, IOCTL codes, `MEM_REQUEST`.
- `km/` - kernel driver. Creates `\Device\ioctl-mem` with the symlink `\DosDevices\ioctl-mem`.
- `um/` - console client. Resolves a PID or a process name, then sends requests.

## IOCTL interface

All calls use `METHOD_BUFFERED` and pass the full `MEM_REQUEST` as both input and output.

| IOCTL | Input fields | Output field |
| --- | --- | --- |
| `IOCTL_MEM_GET_BASE` | `pid` | `value` = base address |
| `IOCTL_MEM_GET_DTB` | `pid` | `value` = CR3 / DTB |
| `IOCTL_MEM_READ` | `pid`, `address`, `size` | `data`, `value` = bytes read |
| `IOCTL_MEM_WRITE` | `pid`, `address`, `size`, `data` | `value` = bytes written |
| `IOCTL_MEM_READ_PHYS` | `address` = physical address, `size` | `data`, `value` = bytes read |
| `IOCTL_MEM_WRITE_PHYS` | `address` = physical address, `size`, `data` | `value` = bytes written |
| `IOCTL_MEM_TEST_PAGE` | none | `value` = physical address of the driver test page |

`size` is capped at `MEM_MAX_SIZE` (0x1000). `value` is 0 when the lookup fails, the process is gone or the address is invalid.

## Usage

```
ioctl-mem-um.exe                       self test: base, dtb, process read, phys read/write on the test page
ioctl-mem-um.exe <pid|name>            print base and dtb
ioctl-mem-um.exe read <pid|name> <hex addr> [size]
ioctl-mem-um.exe write <pid|name> <hex addr> <hex byte> [<hex byte>...]
ioctl-mem-um.exe readphys <hex phys> [size]
ioctl-mem-um.exe writephys <hex phys> <hex byte> [<hex byte>...]
```

Example:

```
ioctl-mem-um.exe notepad.exe
ioctl-mem-um.exe read notepad.exe 7FF600000000 32
ioctl-mem-um.exe write 1234 7FF600001000 90 90
ioctl-mem-um.exe readphys 100000 32
```

## Build

Requirements:

- Visual Studio 2022 or newer with the C++ workload
- Windows Driver Kit (WDK) with kernel headers (`km` folder)
- Windows SDK 10.0.28000.0 (or set `WindowsTargetPlatformVersion` in the `.vcxproj` to your installed WDK version)

Build `km\ioctl-mem.vcxproj` as `Release | x64` -> `km\x64\Release\ioctl-mem.sys`.

Build `um\ioctl-mem-um.vcxproj` as `Release | x64` -> `um\x64\Release\ioctl-mem-um.exe`.

The driver `.vcxproj` disables signing and API validation so it builds without a certificate. Sign the `.sys` before loading it.

## Run

1. Sign `ioctl-mem.sys`.
2. Register and start it as a service:
   ```
   sc create ioctl-mem type= kernel binPath= C:\path\ioctl-mem.sys
   sc start ioctl-mem
   ```
3. Run `ioctl-mem-um.exe` with the arguments above.
4. Stop it with `sc stop ioctl-mem`.

## Notes

- `get_dtb` attaches to the target process while it reads CR3. The fallback offset `0x28` in `EPROCESS` can differ between Windows versions. Check it before you trust the value.
- The DTB is only an address value here. Translation is left to the caller: translate a virtual address with the DTB, then use `readphys` / `writephys` on the physical address.
- `readphys` and `writephys` map a page window with `MmMapIoSpaceEx`. A bad address returns 0 bytes. Writing a random physical address can corrupt the system or bugcheck the machine: only write to addresses you own or translated on purpose.
- The self test writes only to the driver test page. Under VBS / HVCI some physical ranges cannot be mapped and the call returns 0 bytes.
- `METHOD_BUFFERED` copies the whole `MEM_REQUEST` (about 4 KB) on every call. That is fine for a demo but slower than a small header plus a separate buffer.
- The driver looks up the process on every request. It does not keep a handle or reference between calls.
- Any user-mode process that can open the device can read and write other processes. Set a device ACL if you expose it.
- This project is for education and research.

## Disclaimer

This project is published for education and research only. I am not responsible for what you do with it. I am not responsible for any ban, ban evasion, damage, data loss, system instability or legal consequence caused by using this code or a modified version of it. You load it on your own machine at your own risk and you are responsible for following the law and the terms of any software or service you use it with.
