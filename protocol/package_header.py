"""Format-1 package header shared by the packer and transport clients."""
import struct

HEADER_SIZE = 256
MAX_PACKAGE_SIZE = 0x1000000
TITLE_SECTION_KIND = 7
BASE_SECTION_KINDS = (1, 2, 3, 4)
SECTION_KINDS = (*BASE_SECTION_KINDS, 5, TITLE_SECTION_KIND)


def section_count(data):
    if not HEADER_SIZE <= len(data) <= MAX_PACKAGE_SIZE or data[:8] != b'TRPKG001':
        raise ValueError('invalid format-1 size or magic')
    fmt, header, total, table, count, entry, flags = struct.unpack_from('<HH5I', data, 8)
    level, = struct.unpack_from('<I', data, 184)
    allowed = SECTION_KINDS if level >= 5 else BASE_SECTION_KINDS
    if ((fmt, header, total, table, entry, flags) != (1, HEADER_SIZE, len(data), HEADER_SIZE, 16, 0)
            or not 1 <= count <= len(allowed) or table + count * entry > total):
        raise ValueError('invalid format-1 package header')
    return count
