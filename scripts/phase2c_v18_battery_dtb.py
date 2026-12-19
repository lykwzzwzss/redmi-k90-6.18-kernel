#!/usr/bin/env python3
"""Create the v18 battery-candidate DTB payload.

The stock vendor_boot DTB is a concatenation of eight FDT blobs.  This tool
changes exactly one property in each blob:
  /soc/qcom,pmic_glink/qcom,battery_charger: status = "disabled" -> "okay"
Everything else is left untouched.  The result is only a candidate and must
remain gated by REQUIRES_USER_APPROVAL_FOR_DTB_STATUS.
"""
import argparse
import difflib
import hashlib
import shutil
import struct
import subprocess
from pathlib import Path

NODE = "/soc/qcom,pmic_glink/qcom,battery_charger"
PROP = "status"
OLD = "disabled"
NEW = "okay"


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def split_blobs(data):
    blobs = []
    pos = 0
    while pos < len(data):
        if data[pos:pos + 4] != b"\xd0\x0d\xfe\xed":
            raise SystemExit(f"bad FDT magic at {pos}: {data[pos:pos+4].hex()}")
        total = struct.unpack(">I", data[pos + 4:pos + 8])[0]
        if pos + total > len(data):
            raise SystemExit(f"FDT at {pos} exceeds payload")
        blobs.append(data[pos:pos + total])
        pos += total
    return blobs


def fdtget(path, node, prop):
    return subprocess.check_output(
        ["fdtget", str(path), node, prop], text=True
    ).strip()


def fdtput(path, node, prop, value):
    subprocess.run(
        ["fdtput", "-t", "s", str(path), node, prop, value], check=True
    )


def decode(path):
    proc = subprocess.run(
        ["dtc", "-I", "dtb", "-O", "dts", str(path)],
        check=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
    )
    return proc.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--stock-dtb", required=True)
    ap.add_argument("--out-dtb", required=True)
    ap.add_argument("--work-dir", required=True)
    ap.add_argument("--evidence-dir", required=True)
    ap.add_argument("--diff-out", required=True)
    args = ap.parse_args()

    stock = Path(args.stock_dtb)
    out_dtb = Path(args.out_dtb)
    work = Path(args.work_dir)
    evid = Path(args.evidence_dir)
    work.mkdir(parents=True, exist_ok=True)
    evid.mkdir(parents=True, exist_ok=True)

    stock_data = stock.read_bytes()
    blobs = split_blobs(stock_data)
    if len(blobs) != 8:
        raise SystemExit(f"expected 8 FDT blobs, got {len(blobs)}")

    out_blobs = []
    stock_hashes = []
    new_hashes = []
    diff_text = []
    verify_lines = []
    semantic_ok = []

    for index, blob in enumerate(blobs):
        stock_blob = work / f"stock_blob{index}.dtb"
        new_blob = work / f"candidate_blob{index}.dtb"
        stock_blob.write_bytes(blob)
        shutil.copy2(stock_blob, new_blob)

        old_status = fdtget(new_blob, NODE, PROP)
        compatible = fdtget(new_blob, NODE, "compatible")
        if old_status != OLD:
            raise SystemExit(f"blob {index}: status is {old_status!r}, expected {OLD!r}")
        if compatible != "qcom,battery-charger":
            raise SystemExit(f"blob {index}: compatible is {compatible!r}")
        fdtput(new_blob, NODE, PROP, NEW)
        new_status = fdtget(new_blob, NODE, PROP)
        if new_status != NEW:
            raise SystemExit(f"blob {index}: status is {new_status!r}, expected {NEW!r}")

        old_dts = decode(stock_blob)
        new_dts = decode(new_blob)
        diff = list(difflib.unified_diff(
            old_dts.splitlines(keepends=True), new_dts.splitlines(keepends=True),
            fromfile=f"stock_blob{index}.dtb.dts", tofile=f"candidate_blob{index}.dtb.dts",
        ))
        removed = [line for line in diff if line.startswith("-") and not line.startswith("---")]
        added = [line for line in diff if line.startswith("+") and not line.startswith("+++")]
        expected_removed = ['-\t\t\t\tstatus = "disabled";\n']
        expected_added = ['+\t\t\t\tstatus = "okay";\n']
        if removed != expected_removed or added != expected_added:
            raise SystemExit(
                f"blob {index}: unexpected semantic diff removed={removed!r} added={added!r}"
            )
        if "qcom,pmic_glink" not in old_dts or NODE.split("/")[-1] not in old_dts:
            raise SystemExit(f"blob {index}: decoded tree missing battery node")
        semantic_ok.append(index)
        stock_hashes.append((index, sha256(stock_blob), len(blob)))
        new_hashes.append((index, sha256(new_blob), new_blob.stat().st_size))
        diff_text.append(f"===== blob {index}: {NODE} {PROP}: {OLD!r} -> {NEW!r} =====\n")
        diff_text.extend(diff)
        verify_lines.append(
            f"blob={index} stock_sha256={sha256(stock_blob)} "
            f"candidate_sha256={sha256(new_blob)} "
            f"status_old={old_status} status_new={new_status} "
            f"compatible={compatible} semantic_changed_properties=1 "
            f"all_other_nodes_properties_unchanged=PASS"
        )
        out_blobs.append(new_blob.read_bytes())

    concatenated = b"".join(out_blobs)
    out_dtb.parent.mkdir(parents=True, exist_ok=True)
    out_dtb.write_bytes(concatenated)

    if split_blobs(concatenated) != out_blobs:
        raise SystemExit("candidate DTB failed concat/re-split check")
    if len(concatenated) == len(stock_data) and concatenated == stock_data:
        raise SystemExit("candidate DTB is identical to stock")

    with open(evid / "stock_dtb_blobs.sha256", "w") as f:
        for index, digest, size in stock_hashes:
            f.write(f"{digest}  stock_blob{index}.dtb size={size}\n")
    with open(evid / "battery_candidate_dtb_blobs.sha256", "w") as f:
        for index, digest, size in new_hashes:
            f.write(f"{digest}  candidate_blob{index}.dtb size={size}\n")
    with open(args.diff_out, "w") as f:
        f.writelines(diff_text)
    with open(evid / "dtb_battery_status_verify.txt", "w") as f:
        f.write("REQUIRES_USER_APPROVAL_FOR_DTB_STATUS\n")
        f.write(f"stock_dtb={stock}\n")
        f.write(f"stock_dtb_sha256={sha256(stock)}\n")
        f.write(f"stock_dtb_size={len(stock_data)}\n")
        f.write(f"fdt_blob_count={len(blobs)}\n")
        f.write(f"candidate_dtb={out_dtb}\n")
        f.write(f"candidate_dtb_sha256={sha256(out_dtb)}\n")
        f.write(f"candidate_dtb_size={len(concatenated)}\n")
        f.write(f"changed_node={NODE}\n")
        f.write(f"changed_property={PROP}\n")
        f.write(f"changed_value={OLD} -> {NEW}\n")
        for line in verify_lines:
            f.write(line + "\n")
        f.write("ONLY_STATUS_PROPERTY_CHANGED_IN_ALL_8_FDTS=PASS\n")
        f.write("DTB_SEMANTIC_DIFF_ZERO_OTHER_CHANGES=PASS\n")
        f.write("BATTERY_DTB_CANDIDATE_RESULT=PASS\n")

    print((evid / "dtb_battery_status_verify.txt").read_text(), end="")
    print(f"diff_lines={len(diff_text)}")


if __name__ == "__main__":
    main()
