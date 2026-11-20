#!/usr/bin/env python3
"""Download and/or extract Kindle Scribe 2022 & 2025 update .bin firmware packages
and pull required/inspection assets from rootfs.img.gz without needing sudo or loop mounts.
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import os
import posixpath
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Tuple


FIRMWARE_URLS: Dict[str, Dict[str, str]] = {
    "2022": {
        "name": "Kindle Scribe (2022 / bellatrix3_barolo) 5.20.2 (4935780048)",
        "filename": "update-J2002-bellatrix3_barolo-048-fwo_4935780048.bin",
        "dir": "scribe 2022",
        "url": "https://d1s31zyz7dcc2d.cloudfront.net/2026/10/27/14c585b5-5751-44e8-9634-392786e6dabb/update-J2002-bellatrix3_barolo-048-fwo_4935780048.bin",
    },
    "2025": {
        "name": "Kindle Scribe (2025 / platpa6_paloma) 5.20.2 (4935770048)",
        "filename": "update-J2002-platpa6_paloma-048-fwo_4935770048.bin",
        "dir": "scribe 2025",
        "url": "https://d1s31zyz7dcc2d.cloudfront.net/2026/10/27/5483caa6-495e-48cf-9726-e1198dc362d9/update-J2002-platpa6_paloma-048-fwo_4935770048.bin",
    },
}

# Files needed from 2025 rootfs.img.gz
REQUIRED_2025_ASSETS: List[Tuple[str, str]] = [
    ("app/refine/hw_fonts.f32bin", "app/refine/hw_fonts.f32bin"),
    ("app/refine/hw_fonts_print.f32bin", "app/refine/hw_fonts_print.f32bin"),
    ("app/KPPMainApp/res/KPPUISetting/Alexa_events.svg", "app/KPPMainApp/res/KPPUISetting/Alexa_events.svg"),
    ("app/KPPMainApp/res/KPPUISetting/Alexa_questions.svg", "app/KPPMainApp/res/KPPUISetting/Alexa_questions.svg"),
    ("app/KPPMainApp/res/KPPUISetting/Alexa_summarize.svg", "app/KPPMainApp/res/KPPUISetting/Alexa_summarize.svg"),
]

# Optional reverse-engineering / Hermes inspection files (--inspect)
INSPECTION_ASSETS: List[str] = [
    "app/bin/KPPMainAppV2",
    "app/KPPMainApp/js/KPPMainApp.js.hbc",
    "etc/deviceTypes.conf",
    "etc/deviceConfig.conf",
    "opt/var/local/reg/ServerConfig.db",
    "opt/factory/rootfs_md5_list",
]

# Amazon Kindle DM obfuscation lookup table: dm(b) = (((b ^ 0x7A) >> 4) | ((b ^ 0x7A) << 4)) & 0xFF
_DM_TABLE = bytes((((b ^ 0x7A) >> 4) | ((b ^ 0x7A) << 4)) & 0xFF for b in range(256))

RECOVERY_V2_BLOCK_SIZE = 131072
BUNDLE_MAGICS = (b"FB03", b"FB02", b"FB01", b"FC04", b"FD04", b"FL01", b"FC02", b"FD03")


class _DMStream(io.RawIOBase):
    """Streaming file wrapper that applies Kindle DM deobfuscation on read."""

    def __init__(self, fp):
        self._fp = fp

    def readable(self) -> bool:
        return True

    def read(self, size: int = -1) -> bytes:
        chunk = self._fp.read(size)
        return chunk.translate(_DM_TABLE) if chunk else b""

    def readinto(self, b) -> int:
        n = len(b)
        data = self.read(n)
        k = len(data)
        b[:k] = data
        return k


def md5_file(path: Path) -> str:
    h = hashlib.md5()
    with path.open("rb") as f:
        while True:
            blk = f.read(1024 * 1024)
            if not blk:
                break
            h.update(blk)
    return h.hexdigest()


def rc4_crypt(data: bytes, key: bytes = b"amazonkindle") -> bytes:
    s = list(range(256))
    j = 0
    for i in range(256):
        j = (j + s[i] + key[i % len(key)]) & 0xFF
        s[i], s[j] = s[j], s[i]
    out = bytearray(len(data))
    i = 0
    j = 0
    for idx, byte in enumerate(data):
        i = (i + 1) & 0xFF
        j = (j + s[i]) & 0xFF
        s[i], s[j] = s[j], s[i]
        out[idx] = byte ^ s[(s[i] + s[j]) & 0xFF]
    return bytes(out)


def download_file(url: str, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() and dest.stat().st_size > 0:
        print(f"Using existing download: {dest} ({dest.stat().st_size:,} bytes)")
        return
    tmp = dest.with_suffix(dest.suffix + ".part")
    print(f"Downloading {url}\n  -> {dest}")
    req = urllib.request.Request(url, headers={"User-Agent": "Scribe2025UI-extract/1.0"})
    with urllib.request.urlopen(req) as resp, tmp.open("wb") as out:
        total = int(resp.headers.get("Content-Length", "0") or "0")
        downloaded = 0
        last_pct = -1
        while True:
            buf = resp.read(1024 * 1024)
            if not buf:
                break
            out.write(buf)
            downloaded += len(buf)
            if total > 0:
                pct = (downloaded * 100) // total
                if pct >= last_pct + 5 or downloaded == total:
                    last_pct = pct
                    sys.stdout.write(
                        f"\r  {downloaded / (1024 * 1024):.1f} / {total / (1024 * 1024):.1f} MiB ({pct}%)"
                    )
                    sys.stdout.flush()
    if total > 0:
        print()
    tmp.replace(dest)


def find_kindletool() -> Optional[str]:
    found = shutil.which("kindletool")
    if found:
        return found
    for cand in ("/opt/homebrew/bin/kindletool", "/usr/local/bin/kindletool"):
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
    return None


def _safe_tar_extract(tar: tarfile.TarFile, dest_dir: Path) -> None:
    dest_resolved = dest_dir.resolve()
    dest_dir.mkdir(parents=True, exist_ok=True)
    for member in tar:
        rel = posixpath.normpath(member.name.lstrip("./"))
        if rel in ("", "."):
            continue
        if rel.startswith("/") or rel == ".." or rel.startswith("../"):
            raise ValueError(f"Refusing unsafe tar member path: {member.name}")
        target = (dest_resolved / rel).resolve()
        if target != dest_resolved and dest_resolved not in target.parents:
            raise ValueError(f"Tar member escapes destination: {member.name}")

        if member.isdir():
            target.mkdir(parents=True, exist_ok=True)
        elif member.isreg():
            target.parent.mkdir(parents=True, exist_ok=True)
            src = tar.extractfile(member)
            if src is None:
                continue
            with src, target.open("wb") as out:
                shutil.copyfileobj(src, out, length=1024 * 1024)
            if member.mode & 0o111:
                os.chmod(target, 0o755)
            else:
                os.chmod(target, 0o644)
        elif member.issym():
            link_target = member.linkname
            if os.path.isabs(link_target):
                raise ValueError(f"Refusing absolute symlink in tar: {member.name} -> {link_target}")
            resolved_link = (target.parent / link_target).resolve()
            if resolved_link != dest_resolved and dest_resolved not in resolved_link.parents:
                raise ValueError(f"Refusing escaping symlink in tar: {member.name} -> {link_target}")
            target.parent.mkdir(parents=True, exist_ok=True)
            if target.exists() or target.is_symlink():
                target.unlink()
            os.symlink(link_target, target)


def _locate_payload_offset(bin_path: Path) -> Tuple[str, int]:
    """Parse Kindle SP01 + FB03/FC04/FD04/FL01 headers and return (bundle_magic, payload_offset)."""
    with bin_path.open("rb") as f:
        head = f.read(4096)
    if len(head) < 64:
        raise ValueError(f"File too small to be a Kindle update package: {bin_path}")

    pos = 0
    if head[:4] == b"SP01":
        cert_num = struct.unpack_from("<I", head, 4)[0]
        sig_len = 128 if cert_num == 0 else 256
        guessed = 64 + sig_len
        if guessed + 4 <= len(head) and head[guessed : guessed + 4] in BUNDLE_MAGICS:
            pos = guessed
        else:
            found = -1
            for magic in BUNDLE_MAGICS:
                idx = head.find(magic, 8, 1024)
                if idx != -1 and (found == -1 or idx < found):
                    found = idx
            if found == -1:
                raise ValueError(f"Could not find inner update bundle inside SP01 envelope in {bin_path}")
            pos = found

    magic = head[pos : pos + 4].decode("ascii", errors="replace")
    if magic == "FB03":
        payload_offset = pos + RECOVERY_V2_BLOCK_SIZE
    elif magic in ("FC04", "FD04", "FL01"):
        # OTA V2 fixed header is 56 bytes (magic[4] + src[8] + tgt[8] + num_dev[2] + crit[1] + pad[1] + md5[32]),
        # followed by 2*num_dev device IDs and variable metadata; locate DM-mangled gzip header (1f 8b 08).
        num_dev = struct.unpack_from("<H", head, pos + 20)[0]
        search_start = pos + 56 + 2 * num_dev
        gz_dm_magic = bytes([_DM_TABLE.index(0x1F), _DM_TABLE.index(0x8B), _DM_TABLE.index(0x08)])
        idx = head.find(gz_dm_magic, search_start)
        if idx == -1:
            raise ValueError(f"Could not locate gzip payload inside {magic} package: {bin_path}")
        payload_offset = idx
    elif magic in ("FB01", "FB02", "FC02", "FD03"):
        gz_dm_magic = bytes([_DM_TABLE.index(0x1F), _DM_TABLE.index(0x8B), _DM_TABLE.index(0x08)])
        idx = head.find(gz_dm_magic, pos + 8)
        if idx == -1:
            raise ValueError(f"Could not locate gzip payload inside {magic} package: {bin_path}")
        payload_offset = idx
    else:
        raise ValueError(f"Unsupported Kindle update bundle magic {magic!r} in {bin_path}")

    with bin_path.open("rb") as f:
        f.seek(payload_offset)
        probe = f.read(3).translate(_DM_TABLE)
    if probe[:2] != b"\x1f\x8b":
        raise ValueError(
            f"Expected gzip stream at offset {payload_offset} in {bin_path}, got {probe.hex()}"
        )
    return magic, payload_offset


def unpack_bin_python(bin_path: Path, out_dir: Path) -> None:
    magic, payload_offset = _locate_payload_offset(bin_path)
    print(f"Unpacking {bin_path.name} ({magic} @ offset {payload_offset}) with pure-Python extractor...")
    with tempfile.TemporaryDirectory(prefix="scribe-bin-") as tmp:
        stage_dir = Path(tmp) / "unpacked"
        with bin_path.open("rb") as raw_f:
            raw_f.seek(payload_offset)
            dm_stream = io.BufferedReader(_DMStream(raw_f), buffer_size=1024 * 1024)
            with tarfile.open(fileobj=dm_stream, mode="r|gz") as tar:
                _safe_tar_extract(tar, stage_dir)
        if out_dir.exists():
            shutil.rmtree(out_dir)
        shutil.move(str(stage_dir), str(out_dir))


def unpack_bin(bin_path: Path, out_dir: Path, force_python: bool = False) -> None:
    kt = None if force_python else find_kindletool()
    if kt:
        print(f"Unpacking {bin_path.name} with {kt}...")
        with tempfile.TemporaryDirectory(prefix="scribe-kt-") as tmp:
            stage_dir = Path(tmp) / "unpacked"
            subprocess.run([kt, "extract", str(bin_path), str(stage_dir)], check=True)
            if out_dir.exists():
                shutil.rmtree(out_dir)
            shutil.move(str(stage_dir), str(out_dir))
    else:
        unpack_bin_python(bin_path, out_dir)


class Ext2Reader:
    """Minimal read-only pure-Python ext2/ext4 filesystem reader for uncompressed rootfs images."""

    S_IFMT = 0xF000
    S_IFLNK = 0xA000
    S_IFREG = 0x8000
    S_IFDIR = 0x4000
    EXT4_EXTENTS_FL = 0x80000

    def __init__(self, image_path: Path):
        self._fp = image_path.open("rb")
        self._fp.seek(1024)
        sb = self._fp.read(1024)
        if len(sb) < 1024:
            raise ValueError("Truncated ext2 superblock")

        (
            self.inodes_count,
            self.blocks_count,
            _,
            _,
            _,
            self.first_data_block,
            log_block_size,
        ) = struct.unpack_from("<7I", sb, 0)
        self.blocks_per_group, _, self.inodes_per_group = struct.unpack_from("<3I", sb, 32)
        magic = struct.unpack_from("<H", sb, 56)[0]
        if magic != 0xEF53:
            raise ValueError(f"Invalid ext2/ext4 superblock magic: 0x{magic:04x}")
        self.rev_level = struct.unpack_from("<I", sb, 76)[0]
        self.inode_size = struct.unpack_from("<H", sb, 88)[0] if self.rev_level >= 1 else 128
        _, self.feat_incompat, _ = struct.unpack_from("<3I", sb, 92)
        desc_size = struct.unpack_from("<H", sb, 254)[0] if (self.feat_incompat & 0x80) else 32
        self.desc_size = max(desc_size, 32)
        self.block_size = 1024 << log_block_size

        bgdt_offset = (self.first_data_block + 1) * self.block_size
        num_groups = (self.inodes_count + self.inodes_per_group - 1) // self.inodes_per_group
        self._fp.seek(bgdt_offset)
        bgdt = self._fp.read(num_groups * self.desc_size)
        self._inode_tables: List[int] = []
        for g in range(num_groups):
            off = g * self.desc_size
            lo = struct.unpack_from("<I", bgdt, off + 8)[0]
            hi = struct.unpack_from("<I", bgdt, off + 40)[0] if (self.feat_incompat & 0x80 and self.desc_size >= 64) else 0
            self._inode_tables.append((hi << 32) | lo)

    def close(self) -> None:
        self._fp.close()

    def __enter__(self) -> "Ext2Reader":
        return self

    def __exit__(self, *args) -> None:
        self.close()

    def _read_block(self, block_nr: int) -> bytes:
        if block_nr == 0:
            return b"\x00" * self.block_size
        self._fp.seek(block_nr * self.block_size)
        data = self._fp.read(self.block_size)
        if len(data) < self.block_size:
            data += b"\x00" * (self.block_size - len(data))
        return data

    def _read_inode(self, inode_num: int) -> Tuple[int, int, int, int, bytes]:
        if inode_num < 1 or inode_num > self.inodes_count:
            raise FileNotFoundError(f"Invalid inode {inode_num}")
        group = (inode_num - 1) // self.inodes_per_group
        index = (inode_num - 1) % self.inodes_per_group
        offset = self._inode_tables[group] * self.block_size + index * self.inode_size
        self._fp.seek(offset)
        raw = self._fp.read(max(self.inode_size, 128))
        i_mode = struct.unpack_from("<H", raw, 0)[0]
        i_size_lo = struct.unpack_from("<I", raw, 4)[0]
        i_blocks = struct.unpack_from("<I", raw, 28)[0]
        i_flags = struct.unpack_from("<I", raw, 32)[0]
        i_block = raw[40:100]
        size = i_size_lo
        if self.rev_level >= 1 and (i_mode & self.S_IFMT) == self.S_IFREG:
            i_size_hi = struct.unpack_from("<I", raw, 108)[0]
            size |= i_size_hi << 32
        return i_mode, size, i_blocks, i_flags, i_block

    def _iter_extent_blocks(self, header_bytes: bytes, logical_limit: int) -> Iterable[int]:
        eh_magic, eh_entries, _, eh_depth = struct.unpack_from("<4H", header_bytes, 0)
        if eh_magic != 0xF30A:
            raise ValueError(f"Invalid ext4 extent magic: 0x{eh_magic:04x}")
        if eh_depth == 0:
            pos = 0
            for idx in range(eh_entries):
                ee_block, ee_len, ee_start_hi, ee_start_lo = struct.unpack_from("<IHHI", header_bytes, 12 + idx * 12)
                ee_len_real = ee_len & 0x7FFF
                uninitialized = (ee_len > 32768)
                phys = (ee_start_hi << 32) | ee_start_lo
                while pos < ee_block and pos < logical_limit:
                    yield 0
                    pos += 1
                for k in range(ee_len_real):
                    if pos >= logical_limit:
                        return
                    yield 0 if uninitialized else (phys + k)
                    pos += 1
        else:
            for idx in range(eh_entries):
                _, ei_leaf_lo, ei_leaf_hi = struct.unpack_from("<IHH", header_bytes, 12 + idx * 12)
                child = self._read_block((ei_leaf_hi << 32) | ei_leaf_lo)
                yield from self._iter_extent_blocks(child, logical_limit)

    def _iter_indirect(self, block_nr: int, depth: int, remaining: List[int]) -> Iterable[int]:
        if remaining[0] <= 0:
            return
        ptrs_per_block = self.block_size // 4
        if block_nr == 0:
            count = min(remaining[0], ptrs_per_block ** depth)
            remaining[0] -= count
            for _ in range(count):
                yield 0
            return
        raw = self._read_block(block_nr)
        ptrs = struct.unpack_from(f"<{ptrs_per_block}I", raw, 0)
        if depth == 1:
            for p in ptrs:
                if remaining[0] <= 0:
                    return
                remaining[0] -= 1
                yield p
        else:
            for p in ptrs:
                if remaining[0] <= 0:
                    return
                yield from self._iter_indirect(p, depth - 1, remaining)

    def _iter_inode_blocks(self, i_flags: int, i_block: bytes, size: int) -> Iterable[int]:
        num_blocks = (size + self.block_size - 1) // self.block_size
        if num_blocks == 0:
            return
        if i_flags & self.EXT4_EXTENTS_FL:
            emitted = 0
            for b in self._iter_extent_blocks(i_block, num_blocks):
                yield b
                emitted += 1
            while emitted < num_blocks:
                yield 0
                emitted += 1
            return

        ptrs = struct.unpack_from("<15I", i_block, 0)
        rem = [num_blocks]
        for idx in range(12):
            if rem[0] <= 0:
                return
            rem[0] -= 1
            yield ptrs[idx]
        if rem[0] > 0:
            yield from self._iter_indirect(ptrs[12], 1, rem)
        if rem[0] > 0:
            yield from self._iter_indirect(ptrs[13], 2, rem)
        if rem[0] > 0:
            yield from self._iter_indirect(ptrs[14], 3, rem)

    def read_inode_data(self, inode_num: int) -> bytes:
        i_mode, size, i_blocks, i_flags, i_block = self._read_inode(inode_num)
        if (i_mode & self.S_IFMT) == self.S_IFLNK and i_blocks == 0 and size <= 60:
            return i_block[:size]
        out = bytearray()
        left = size
        for blk in self._iter_inode_blocks(i_flags, i_block, size):
            chunk = self._read_block(blk)
            take = min(left, self.block_size)
            out.extend(chunk[:take])
            left -= take
            if left <= 0:
                break
        return bytes(out)

    def _dir_lookup(self, dir_inode: int, name: str) -> Optional[int]:
        data = self.read_inode_data(dir_inode)
        pos = 0
        target = name.encode("utf-8")
        while pos + 8 <= len(data):
            inode, rec_len, name_len, _ = struct.unpack_from("<IHBB", data, pos)
            if rec_len < 8:
                break
            if inode != 0 and name_len > 0:
                entry_name = data[pos + 8 : pos + 8 + name_len]
                if entry_name == target:
                    return inode
            pos += rec_len
        return None

    def resolve_path(self, path: str, max_symlinks: int = 16) -> int:
        parts = [p for p in path.split("/") if p and p != "."]
        cur_inode = 2  # root inode
        symlinks = 0
        stack = list(reversed(parts))
        traversed: List[str] = []
        while stack:
            part = stack.pop()
            if part == "..":
                if traversed:
                    traversed.pop()
                nxt = self._dir_lookup(cur_inode, "..")
                cur_inode = nxt if nxt else 2
                continue
            nxt = self._dir_lookup(cur_inode, part)
            if nxt is None:
                raise FileNotFoundError(f"Path not found inside rootfs: /{path} (missing {part!r})")
            i_mode, _, _, _, _ = self._read_inode(nxt)
            if (i_mode & self.S_IFMT) == self.S_IFLNK:
                symlinks += 1
                if symlinks > max_symlinks:
                    raise RuntimeError(f"Too many symlinks resolving /{path}")
                target = self.read_inode_data(nxt).decode("utf-8", errors="replace")
                if target.startswith("/"):
                    cur_inode = 2
                    traversed.clear()
                else:
                    # Relative to current directory
                    pass
                for seg in reversed([s for s in target.split("/") if s and s != "."]):
                    stack.append(seg)
            else:
                cur_inode = nxt
                traversed.append(part)
        return cur_inode

    def extract_file(self, src_path: str, dest_path: Path) -> Tuple[int, str]:
        inode_num = self.resolve_path(src_path)
        i_mode, size, _, i_flags, i_block = self._read_inode(inode_num)
        if (i_mode & self.S_IFMT) != self.S_IFREG:
            raise ValueError(f"/{src_path} is not a regular file (mode=0x{i_mode:x})")
        dest_path.parent.mkdir(parents=True, exist_ok=True)
        h = hashlib.md5()
        left = size
        with dest_path.open("wb") as out:
            for blk in self._iter_inode_blocks(i_flags, i_block, size):
                chunk = self._read_block(blk)[: min(left, self.block_size)]
                out.write(chunk)
                h.update(chunk)
                left -= len(chunk)
                if left <= 0:
                    break
        return size, h.hexdigest()


def decompress_rootfs(rootfs_gz: Path, raw_img: Path) -> None:
    print(f"Decompressing {rootfs_gz} to temporary image...")
    with gzip.open(rootfs_gz, "rb") as src, raw_img.open("wb") as dst:
        shutil.copyfileobj(src, dst, length=4 * 1024 * 1024)


def extract_2025_assets(repo_root: Path, stage_refine: bool) -> None:
    rootfs_gz = repo_root / "scribe 2025" / "rootfs.img.gz"
    if not rootfs_gz.is_file():
        raise FileNotFoundError(f"Missing {rootfs_gz}")
    extra_root = repo_root / "scribe-2025-extra-files"
    refine_ready = repo_root / "scribe-2025-mod-ready" / "refine"

    with tempfile.TemporaryDirectory(prefix="scribe25-ext2-") as tmp:
        raw_img = Path(tmp) / "rootfs-2025.img"
        decompress_rootfs(rootfs_gz, raw_img)
        with Ext2Reader(raw_img) as fs:
            print("Extracting 2025 Scribe extra files from rootfs.img.gz:")
            for src_rel, dst_rel in REQUIRED_2025_ASSETS:
                dst = extra_root / dst_rel
                size, digest = fs.extract_file(src_rel, dst)
                print(f"  {dst.relative_to(repo_root)} ({size:,} bytes, md5={digest})")
                if stage_refine and src_rel.startswith("app/refine/"):
                    refine_ready.mkdir(parents=True, exist_ok=True)
                    refine_dst = refine_ready / Path(src_rel).name
                    shutil.copy2(dst, refine_dst)
                    os.chmod(refine_dst, 0o644)
                    print(f"  -> staged {refine_dst.relative_to(repo_root)}")


def extract_inspection_assets(repo_root: Path, targets: List[str]) -> None:
    for key in targets:
        info = FIRMWARE_URLS[key]
        rootfs_gz = repo_root / info["dir"] / "rootfs.img.gz"
        if not rootfs_gz.is_file():
            print(f"Skipping inspection for scribe {key}: {rootfs_gz} not found")
            continue
        out_dir = repo_root / "extracted-rootfs" / f"scribe-{key}"
        with tempfile.TemporaryDirectory(prefix=f"scribe{key}-inspect-") as tmp:
            raw_img = Path(tmp) / f"rootfs-{key}.img"
            decompress_rootfs(rootfs_gz, raw_img)
            with Ext2Reader(raw_img) as fs:
                print(f"Extracting inspection files for scribe {key} -> {out_dir.relative_to(repo_root)}:")
                for rel in INSPECTION_ASSETS:
                    dst = out_dir / rel
                    try:
                        size, digest = fs.extract_file(rel, dst)
                        print(f"  /{rel} ({size:,} bytes, md5={digest})")
                    except FileNotFoundError as e:
                        print(f"  /{rel}: skipped ({e})")
                devcfg = out_dir / "etc" / "deviceConfig.conf"
                if devcfg.is_file():
                    ini_path = out_dir / "deviceConfig.ini"
                    ini_path.write_bytes(rc4_crypt(devcfg.read_bytes(), b"amazonkindle"))
                    print(f"  -> decrypted {ini_path.relative_to(repo_root)}")


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Download and extract Kindle Scribe 2022/2025 .bin update packages and rootfs assets."
    )
    parser.add_argument(
        "--scribe-2022",
        type=Path,
        help="Path to local Kindle Scribe 2022 update .bin file",
    )
    parser.add_argument(
        "--scribe-2025",
        type=Path,
        help="Path to local Kindle Scribe 2025 update .bin file",
    )
    parser.add_argument(
        "--download",
        action="store_true",
        help="Download official Amazon update .bin package(s) into firmware-bins/ and extract them",
    )
    parser.add_argument(
        "--only",
        choices=("2022", "2025", "both"),
        default="both",
        help="Which firmware(s) to process for --download, --from-existing, or --inspect (default: both)",
    )
    parser.add_argument(
        "--from-existing",
        action="store_true",
        help="Skip .bin unpacking and extract assets from existing 'scribe 2025/rootfs.img.gz' (and 2022 if --inspect)",
    )
    parser.add_argument(
        "--no-stage-refine",
        action="store_true",
        help="Do not copy hw_fonts*.f32bin into scribe-2025-mod-ready/refine/",
    )
    parser.add_argument(
        "--inspect",
        action="store_true",
        help="Also extract KPPMainAppV2, KPPMainApp.js.hbc, and device config files into extracted-rootfs/",
    )
    parser.add_argument(
        "--force-python-bin",
        action="store_true",
        help="Force pure-Python .bin extraction even if kindletool is installed",
    )
    args = parser.parse_args(argv)

    repo_root = Path(__file__).resolve().parents[1]
    targets = ["2022", "2025"] if args.only == "both" else [args.only]

    if not any([args.scribe_2022, args.scribe_2025, args.download, args.from_existing]):
        parser.print_help()
        print("\nOfficial Amazon firmware URLs referenced by this script:")
        for key in ("2022", "2025"):
            print(f"  Scribe {key}: {FIRMWARE_URLS[key]['url']}")
        return 0

    if not args.from_existing:
        bin_inputs: Dict[str, Path] = {}
        if args.scribe_2022:
            bin_inputs["2022"] = args.scribe_2022.expanduser().resolve()
        if args.scribe_2025:
            bin_inputs["2025"] = args.scribe_2025.expanduser().resolve()

        if args.download:
            dl_dir = repo_root / "firmware-bins"
            for key in targets:
                if key not in bin_inputs:
                    dest = dl_dir / FIRMWARE_URLS[key]["filename"]
                    download_file(FIRMWARE_URLS[key]["url"], dest)
                    bin_inputs[key] = dest

        for key, bin_path in bin_inputs.items():
            if not bin_path.is_file():
                raise FileNotFoundError(f"Firmware .bin not found: {bin_path}")
            out_dir = repo_root / FIRMWARE_URLS[key]["dir"]
            unpack_bin(bin_path, out_dir, force_python=args.force_python_bin)
            print(f"Unpacked Scribe {key} package -> {out_dir.relative_to(repo_root)}/")

    if (repo_root / "scribe 2025" / "rootfs.img.gz").is_file() and (
        "2025" in targets or args.scribe_2025 is not None
    ):
        extract_2025_assets(repo_root, stage_refine=not args.no_stage_refine)
    elif args.from_existing and "2025" in targets:
        raise FileNotFoundError(f"Expected {repo_root / 'scribe 2025' / 'rootfs.img.gz'} to exist")

    if args.inspect:
        extract_inspection_assets(repo_root, targets)

    print("Done.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
