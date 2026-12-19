#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""Verify security.selinux xattrs embedded in an EROFS image."""
import argparse
import re
import struct
import subprocess
import sys

PREFIX = {
    1: b"user.",
    2: b"system.posix_acl_access",
    3: b"system.posix_acl_default",
    4: b"trusted.",
    5: b"lustre.",
    6: b"security.",
}


def align4(n):
    return (n + 3) & ~3


def parse_entry(data, off, limit):
    if off + 4 > limit:
        raise ValueError("xattr entry header exceeds xattr region")
    name_len, name_index, value_size = struct.unpack_from("<BBH", data, off)
    end = off + 4 + name_len + value_size
    if end > limit:
        raise ValueError("xattr entry exceeds xattr region")
    name = data[off + 4:off + 4 + name_len]
    value = data[off + 4 + name_len:end]
    prefix = PREFIX.get(name_index & 0x7F, b"")
    return prefix + name, value, align4(end)


def read_xattrs(image, dump_tool, path):
    data = open(image, "rb").read()
    sb = data[1024:1152]
    if struct.unpack_from("<I", sb, 0)[0] != 0xE0F5E1E2:
        raise ValueError("bad EROFS magic")
    blksize = 1 << sb[12]
    xattr_blkaddr = struct.unpack_from("<I", sb, 44)[0]
    proc = subprocess.run([dump_tool, "--path=" + path, image],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    match = re.search(r"^NID:\s*(\d+)", proc.stdout, re.M)
    if not match:
        raise ValueError("cannot resolve NID for %s: %s" % (path, proc.stdout.strip()))
    nid = int(match.group(1))
    inode_off = nid * 32
    inode_format = struct.unpack_from("<H", data, inode_off)[0]
    inode_size = 64 if (inode_format & 1) else 32
    xattr_icount = struct.unpack_from("<H", data, inode_off + 2)[0]
    if not xattr_icount:
        return {}
    xattr_size = 12 + 4 * (xattr_icount - 1)
    ibody = inode_off + inode_size
    shared_count = data[ibody + 4]
    if 12 + 4 * shared_count > xattr_size:
        raise ValueError("shared xattr ids exceed xattr region")
    attrs = {}
    for i in range(shared_count):
        xid = struct.unpack_from("<I", data, ibody + 12 + 4 * i)[0]
        off = xattr_blkaddr * blksize + xid * 4
        name, value, _ = parse_entry(data, off, len(data))
        attrs[name.decode("utf-8", "replace")] = value.rstrip(b"\x00").decode("utf-8", "replace")
    off = align4(ibody + 12 + 4 * shared_count)
    limit = ibody + xattr_size
    while off < limit:
        name, value, next_off = parse_entry(data, off, limit)
        if next_off <= off:
            break
        attrs[name.decode("utf-8", "replace")] = value.rstrip(b"\x00").decode("utf-8", "replace")
        off = next_off
    return attrs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", required=True)
    ap.add_argument("--dump", required=True)
    ap.add_argument("--expected-label", required=True)
    ap.add_argument("paths", nargs="+")
    args = ap.parse_args()
    failed = False
    for path in args.paths:
        try:
            attrs = read_xattrs(args.image, args.dump, path)
            label = attrs.get("security.selinux")
            ok = label == args.expected_label
            print("%s security.selinux=%s match=%s" % (path, label, "PASS" if ok else "FAIL"))
            if not ok:
                failed = True
        except Exception as exc:
            print("%s xattr_error=%s" % (path, exc))
            failed = True
    print("EROFS_SELINUX_XATTR=%s" % ("FAIL" if failed else "PASS"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
