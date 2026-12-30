#!/usr/bin/env python3
"""Static PE inspection for the Uni2-ModSprites-Addon UNI2-IM add-on DLL.

Checks, without external tools, that the artifact matches what UNI2-IM's
native add-on host (API v7) loads:

  * 32-bit i386 PE32 DLL (not a 64-bit image or a console executable);
  * exports exactly UNI2_AddonInit and UNI2_AddonShutdown, undecorated
    (no ``@8``/``@0`` stdcall suffixes);
  * imports only the self-contained C/C++ runtime DLLs (KERNEL32.dll and
    msvcrt.dll); in particular it must not require libstdc++/libgcc DLLs,
    Direct3D, user32 or shell32.

Usage:
    python3 tools/verify_addon.py [path/to/Uni2ModSpritesAddon.dll]
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path
from typing import Dict, List

EXPECTED_EXPORTS = {"UNI2_AddonInit", "UNI2_AddonShutdown"}
ALLOWED_IMPORTS = {"kernel32.dll", "msvcrt.dll"}

IMAGE_FILE_MACHINE_I386 = 0x014C
IMAGE_FILE_DLL = 0x2000
PE32_MAGIC = 0x10B


class PeError(Exception):
    pass


class PeFile:
    def __init__(self, data: bytes) -> None:
        self.data = data
        if len(data) < 0x40 or data[:2] != b"MZ":
            raise PeError("missing MZ header")
        e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
        if e_lfanew + 24 > len(data) or data[e_lfanew:e_lfanew + 4] != b"PE\0\0":
            raise PeError("missing PE signature")
        self.pe_offset = e_lfanew
        coff = e_lfanew + 4
        (
            self.machine,
            self.number_of_sections,
            _timestamp,
            _symbol_table,
            _symbols,
            self.optional_header_size,
            self.characteristics,
        ) = struct.unpack_from("<HHIIIHH", data, coff)
        self.optional_offset = coff + 20
        if self.optional_header_size < 96 or self.optional_offset + self.optional_header_size > len(data):
            raise PeError("optional header is truncated")
        self.magic = struct.unpack_from("<H", data, self.optional_offset)[0]
        if self.magic != PE32_MAGIC:
            raise PeError("not a PE32 image (magic=0x%x)" % self.magic)
        self.number_of_rva_and_sizes = struct.unpack_from("<I", data, self.optional_offset + 92)[0]
        self.data_directories_offset = self.optional_offset + 96
        self.section_table_offset = self.optional_offset + self.optional_header_size
        if self.section_table_offset + self.number_of_sections * 40 > len(data):
            raise PeError("section table is truncated")
        self.sections: List[tuple[int, int, int, int]] = []
        for index in range(self.number_of_sections):
            base = self.section_table_offset + index * 40
            virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from(
                "<IIII", data, base + 8
            )
            self.sections.append((virtual_address, max(virtual_size, raw_size), raw_size, raw_pointer))

    def directory(self, index: int) -> tuple[int, int]:
        if index >= self.number_of_rva_and_sizes:
            return (0, 0)
        offset = self.data_directories_offset + index * 8
        return struct.unpack_from("<II", self.data, offset)

    def rva_to_offset(self, rva: int) -> int:
        for virtual_address, mapped_size, raw_size, raw_pointer in self.sections:
            if virtual_address <= rva < virtual_address + mapped_size:
                delta = rva - virtual_address
                if delta >= raw_size:
                    raise PeError("RVA 0x%x points into uninitialized data" % rva)
                return raw_pointer + delta
        raise PeError("RVA 0x%x is outside every section" % rva)

    def read_c_string(self, rva: int) -> str:
        offset = self.rva_to_offset(rva)
        end = self.data.find(b"\0", offset)
        if end < 0:
            raise PeError("unterminated string at RVA 0x%x" % rva)
        return self.data[offset:end].decode("ascii", errors="replace")

    def exports(self) -> List[str]:
        rva, size = self.directory(0)
        if rva == 0 or size == 0:
            return []
        offset = self.rva_to_offset(rva)
        (
            _characteristics,
            _timestamp,
            _major,
            _minor,
            _name_rva,
            _base,
            _number_of_functions,
            number_of_names,
            _address_of_functions,
            address_of_names,
            _address_of_ordinals,
        ) = struct.unpack_from("<IIHHIIIIIII", self.data, offset)
        names: List[str] = []
        names_offset = self.rva_to_offset(address_of_names)
        for index in range(number_of_names):
            name_rva = struct.unpack_from("<I", self.data, names_offset + index * 4)[0]
            names.append(self.read_c_string(name_rva))
        return names

    def imports(self) -> Dict[str, List[str]]:
        rva, size = self.directory(1)
        result: Dict[str, List[str]] = {}
        if rva == 0 or size == 0:
            return result
        offset = self.rva_to_offset(rva)
        while True:
            (
                original_first_thunk,
                _timestamp,
                _forwarder_chain,
                name_rva,
                first_thunk,
            ) = struct.unpack_from("<IIIII", self.data, offset)
            if original_first_thunk == 0 and name_rva == 0 and first_thunk == 0:
                break
            dll = self.read_c_string(name_rva)
            thunk_rva = original_first_thunk if original_first_thunk != 0 else first_thunk
            thunk_offset = self.rva_to_offset(thunk_rva)
            symbols: List[str] = []
            while True:
                entry = struct.unpack_from("<I", self.data, thunk_offset)[0]
                if entry == 0:
                    break
                if entry & 0x80000000:
                    symbols.append("#%d" % (entry & 0xFFFF))
                else:
                    symbols.append(self.read_c_string(entry + 2))
                thunk_offset += 4
            result[dll] = symbols
            offset += 20
        return result


def main() -> int:
    if len(sys.argv) > 2:
        print("usage: python3 tools/verify_addon.py [path/to/Uni2ModSpritesAddon.dll]", file=sys.stderr)
        return 2
    if len(sys.argv) == 2:
        path = Path(sys.argv[1])
    else:
        repo = Path(__file__).resolve().parent.parent
        candidates = (
            repo / "build-addon" / "dist" / "Uni2-ModSprites-Addon" / "Uni2ModSpritesAddon.dll",
            repo / "build" / "dist" / "Uni2-ModSprites-Addon" / "Uni2ModSpritesAddon.dll",
        )
        existing = [candidate for candidate in candidates if candidate.is_file()]
        path = existing[0] if existing else candidates[0]
    if not path.is_file():
        print("error: DLL not found: %s" % path, file=sys.stderr)
        return 1

    errors: List[str] = []
    try:
        pe = PeFile(path.read_bytes())
    except PeError as exc:
        print("error: %s: %s" % (path, exc), file=sys.stderr)
        return 1

    if pe.machine != IMAGE_FILE_MACHINE_I386:
        errors.append("machine is 0x%04x, expected i386 (0x014c)" % pe.machine)
    if not (pe.characteristics & IMAGE_FILE_DLL):
        errors.append("image is not marked as a DLL")
    if pe.magic != PE32_MAGIC:
        errors.append("image is not PE32")

    exports = pe.exports()
    if set(exports) != EXPECTED_EXPORTS:
        errors.append(
            "exports are %s, expected exactly %s"
            % (sorted(exports), sorted(EXPECTED_EXPORTS))
        )
    decorated = [name for name in exports if "@" in name or name.startswith("_")]
    if decorated:
        errors.append("decorated export names found: %s" % decorated)

    imports = pe.imports()
    import_names = {name.lower() for name in imports}
    unexpected = sorted(import_names - ALLOWED_IMPORTS)
    if unexpected:
        errors.append("unexpected imported DLL(s): %s" % ", ".join(unexpected))

    if errors:
        for error in errors:
            print("error: " + error, file=sys.stderr)
        return 1

    print("DLL OK: %s" % path)
    print("  PE32 i386 DLL, %d bytes" % path.stat().st_size)
    print("  exports: %s" % ", ".join(sorted(exports)))
    print(
        "  imports: %s"
        % ", ".join(
            "%s (%d)" % (dll, len(symbols)) for dll, symbols in sorted(imports.items())
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
