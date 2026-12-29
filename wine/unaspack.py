#!/usr/bin/env python3
"""Static ASPack unpacker for Planet.exe (Clonk Planet 4.65).

The ASPack stub crashes under modern Wine (new WoW64 mode, e.g. macOS) and is a
source of trouble on modern Windows too. This tool runs the stub inside the
Unicorn CPU emulator, catches the jump to the original entry point (OEP),
dumps the decompressed image and rebuilds a clean import table.

Requires: pip install unicorn pefile
Usage:    unaspack.py Planet.exe Planet_unpacked.exe
"""
import struct
import sys

import pefile
from unicorn import (UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_INVALID, UC_MODE_32,
                     Uc, UcError)
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EIP, UC_X86_REG_ESP)

STACK_BASE, STACK_SIZE = 0x00100000, 0x00100000
HEAP_BASE, HEAP_SIZE = 0x10000000, 0x04000000
API_BASE, API_SIZE = 0x7E5A0000, 0x00100000
DLL_BASE = 0x60000000  # fake module handles, 0x10000 apart


class Unpacker:
    def __init__(self, path):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.size = self.pe.OPTIONAL_HEADER.SizeOfImage
        self.text_lo = self.base + self.pe.sections[0].VirtualAddress
        self.text_hi = self.text_lo + self.pe.sections[0].Misc_VirtualSize
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.apis = {}        # addr -> (dll, name)
        self.api_by_key = {}  # (dll, name) -> addr
        self.dlls = {}        # handle -> dll name
        self.heap_next = HEAP_BASE
        self.oep = None

    # ---- fake WinAPI -------------------------------------------------------
    def api_addr(self, dll, name):
        key = (dll.lower(), name)
        if key not in self.api_by_key:
            addr = API_BASE + 0x1234 + 0x10 * len(self.api_by_key)
            self.api_by_key[key] = addr
            self.apis[addr] = key
        return self.api_by_key[key]

    def module(self, name):
        name = name.lower()
        if not name.endswith((".dll", ".drv")):
            name += ".dll"
        for h, n in self.dlls.items():
            if n == name:
                return h
        h = DLL_BASE + 0x10000 * (len(self.dlls) + 1)
        self.dlls[h] = name
        return h

    def cstr(self, addr):
        out = b""
        while True:
            c = bytes(self.uc.mem_read(addr, 1))
            if c == b"\0":
                return out.decode("latin1")
            out += c
            addr += 1

    def args(self, n):
        esp = self.uc.reg_read(UC_X86_REG_ESP)
        return struct.unpack("<%dI" % n, self.uc.mem_read(esp + 4, 4 * n))

    def ret(self, value, nargs):
        uc = self.uc
        esp = uc.reg_read(UC_X86_REG_ESP)
        retaddr = struct.unpack("<I", uc.mem_read(esp, 4))[0]
        uc.reg_write(UC_X86_REG_EAX, value & 0xFFFFFFFF)
        uc.reg_write(UC_X86_REG_ESP, esp + 4 + 4 * nargs)
        uc.reg_write(UC_X86_REG_EIP, retaddr)

    def call_api(self, addr):
        dll, name = self.apis[addr]
        if name == "GetModuleHandleA":
            (p,) = self.args(1)
            self.ret(self.base if p == 0 else self.module(self.cstr(p)), 1)
        elif name == "LoadLibraryA":
            (p,) = self.args(1)
            self.ret(self.module(self.cstr(p)), 1)
        elif name == "GetProcAddress":
            h, p = self.args(2)
            dllname = self.dlls.get(h, "kernel32.dll")
            fn = ("#%d" % p) if p < 0x10000 else self.cstr(p)
            self.ret(self.api_addr(dllname, fn), 2)
        elif name == "VirtualAlloc":
            a, size, _, _ = self.args(4)
            size = (size + 0xFFF) & ~0xFFF
            ptr = self.heap_next
            self.heap_next += size + 0x1000
            self.ret(ptr, 4)
        elif name == "VirtualFree":
            self.args(3)
            self.ret(1, 3)
        elif name == "VirtualProtect":
            a, size, prot, oldp = self.args(4)
            if oldp:
                self.uc.mem_write(oldp, struct.pack("<I", 0x40))
            self.ret(1, 4)
        else:
            raise RuntimeError("unhandled API call %s!%s" % (dll, name))

    # ---- emulation ---------------------------------------------------------
    def hook_code(self, uc, address, size, _):
        if API_BASE <= address < API_BASE + API_SIZE:
            self.call_api(address)
        elif self.text_lo <= address < self.text_hi:
            # ASPack temporarily plants a RET at the start of .text and calls it.
            if bytes(uc.mem_read(address, 1)) == b"\xc3":
                return
            self.oep = address
            uc.emu_stop()

    def run(self):
        uc = self.uc
        img = bytearray(self.pe.get_memory_mapped_image())
        img += b"\0" * (self.size - len(img))
        uc.mem_map(self.base, self.size)
        uc.mem_write(self.base, bytes(img))
        uc.mem_map(STACK_BASE, STACK_SIZE)
        uc.mem_map(HEAP_BASE, HEAP_SIZE)
        uc.mem_map(API_BASE, API_SIZE)
        uc.mem_write(API_BASE, b"\xc3" * API_SIZE)
        # Fill the stub's own IAT with fake API addresses.
        for entry in self.pe.DIRECTORY_ENTRY_IMPORT:
            dll = entry.dll.decode()
            self.module(dll)
            for imp in entry.imports:
                fake = self.api_addr(dll, imp.name.decode() if imp.name else "#%d" % imp.ordinal)
                uc.mem_write(imp.address, struct.pack("<I", fake))
        esp = STACK_BASE + STACK_SIZE - 0x100
        uc.mem_write(esp, struct.pack("<I", API_BASE + API_SIZE - 0x10))
        uc.reg_write(UC_X86_REG_ESP, esp)
        uc.hook_add(UC_HOOK_CODE, self.hook_code)
        entry = self.base + self.pe.OPTIONAL_HEADER.AddressOfEntryPoint
        try:
            uc.emu_start(entry, 0, count=500_000_000)
        except UcError as e:
            sys.exit("emulation failed at %#x: %s" % (uc.reg_read(UC_X86_REG_EIP), e))
        if self.oep is None:
            sys.exit("OEP not reached")
        print("OEP: %#x" % self.oep)
        return bytearray(uc.mem_read(self.base, self.size))

    # ---- rebuild -----------------------------------------------------------
    def rebuild(self, dump, out_path):
        # 1. Locate IAT slots holding fake API addresses. Only scan the original
        #    code/data sections (.text/.rdata/.data), not resources or the stub.
        slots = []
        for sec in self.pe.sections[:3]:
            lo = sec.VirtualAddress
            hi = lo + max(sec.Misc_VirtualSize, sec.SizeOfRawData)
            for off in range(lo, hi - 3, 4):
                v = struct.unpack_from("<I", dump, off)[0]
                if v in self.apis:
                    slots.append((off, self.apis[v]))
        # Group contiguous runs per DLL (a thunk array ends with a 0 dword).
        thunks = []  # (iat_rva, dll, [names])
        for off, (dll, name) in slots:
            if thunks and thunks[-1][1] == dll and thunks[-1][0] + 4 * len(thunks[-1][2]) == off:
                thunks[-1][2].append(name)
            else:
                thunks.append((off, dll, [name]))
        print("rebuilt imports: %d DLL blocks, %d functions" % (len(thunks), len(slots)))

        # 2. Build a new .idata section.
        sect_align = self.pe.OPTIONAL_HEADER.SectionAlignment
        file_align = self.pe.OPTIONAL_HEADER.FileAlignment
        new_rva = (self.size + sect_align - 1) // sect_align * sect_align
        desc_size = 20 * (len(thunks) + 1)
        blob = bytearray(desc_size)
        layout = thunks
        # Original-first-thunk arrays, names after.
        oft_offsets = []
        for iat_rva, dll, names in layout:
            oft_offsets.append(len(blob))
            blob += b"\0" * (4 * (len(names) + 1))
        name_rvas = []
        for iat_rva, dll, names in layout:
            dll_off = len(blob)
            blob += dll.encode() + b"\0"
            entries = []
            for n in names:
                if n.startswith("#"):
                    entries.append(0x80000000 | int(n[1:]))
                else:
                    if len(blob) % 2:
                        blob += b"\0"
                    entries.append(new_rva + len(blob))
                    blob += b"\0\0" + n.encode() + b"\0"
            name_rvas.append((dll_off, entries))
        for i, ((iat_rva, dll, names), oft_off, (dll_off, entries)) in enumerate(zip(layout, oft_offsets, name_rvas)):
            struct.pack_into("<IIIII", blob, 20 * i, new_rva + oft_off, 0, 0, new_rva + dll_off, iat_rva)
            for j, e in enumerate(entries):
                struct.pack_into("<I", blob, oft_off + 4 * j, e)
                struct.pack_into("<I", dump, iat_rva + 4 * j, e)  # IAT = OFT on disk
        idata_vsize = (len(blob) + sect_align - 1) // sect_align * sect_align

        # 3. Write PE: every section raw == virtual (unpacked).
        pe = self.pe
        hdr_size = pe.OPTIONAL_HEADER.SizeOfHeaders
        out = bytearray(dump[:hdr_size])
        out_pe = pefile.PE(data=bytes(pe.__data__[:hdr_size]) + b"\0" * 0x1000, fast_load=True)
        sections = pe.sections
        raw_ptr = hdr_size
        sec_hdrs = []
        for s in sections:
            vsize = max(s.Misc_VirtualSize, s.SizeOfRawData)
            vsize = (vsize + sect_align - 1) // sect_align * sect_align
            data = dump[s.VirtualAddress:s.VirtualAddress + vsize]
            data = data.rstrip(b"\0")
            raw_size = (len(data) + file_align - 1) // file_align * file_align
            sec_hdrs.append((s.Name, vsize, s.VirtualAddress, raw_size, raw_ptr, 0xE0000060))
            out += data + b"\0" * (raw_size - len(data))
            raw_ptr += raw_size
        raw_size = (len(blob) + file_align - 1) // file_align * file_align
        sec_hdrs.append((b".idata\0\0", idata_vsize, new_rva, raw_size, raw_ptr, 0xC0000040))
        out += blob + b"\0" * (raw_size - len(blob))

        e_lfanew = struct.unpack_from("<I", out, 0x3C)[0]
        opt = e_lfanew + 24
        opt_size = struct.unpack_from("<H", out, e_lfanew + 20)[0]
        sec_table = opt + opt_size
        if sec_table + 40 * len(sec_hdrs) > hdr_size:
            sys.exit("no room for section header")
        struct.pack_into("<H", out, e_lfanew + 6, len(sec_hdrs))
        for i, (name, vs, va, rs, rp, ch) in enumerate(sec_hdrs):
            struct.pack_into("<8sIIIIIIHHI", out, sec_table + 40 * i, name[:8], vs, va, rs, rp, 0, 0, 0, 0, ch)
        struct.pack_into("<I", out, opt + 16, self.oep - self.base)          # AddressOfEntryPoint
        struct.pack_into("<I", out, opt + 56, new_rva + idata_vsize)         # SizeOfImage
        struct.pack_into("<II", out, opt + 96 + 8 * 1, new_rva, desc_size)   # Import dir
        struct.pack_into("<II", out, opt + 96 + 8 * 5, 0, 0)                 # no relocs
        iat_lo = min(t[0] for t in thunks)
        iat_hi = max(t[0] + 4 * len(t[2]) for t in thunks)
        struct.pack_into("<II", out, opt + 96 + 8 * 12, iat_lo, iat_hi - iat_lo)  # IAT dir
        struct.pack_into("<I", out, opt + 64, 0)                             # checksum
        open(out_path, "wb").write(out)
        print("written %s (%d bytes)" % (out_path, len(out)))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    u = Unpacker(sys.argv[1])
    dump = u.run()
    u.rebuild(dump, sys.argv[2])


if __name__ == "__main__":
    main()
