#!/usr/bin/env python3
"""Read-only AV100 compatibility evidence checker; NO camera I/O or image generation.

Compares four exact partition fingerprints and sizes with the frozen OpenLSC
baseline in compose.py and a separately reported 6.10.42 candidate. It never imports or executes compose.py, accepts only
the expected evidence fields, and cannot authorize an installation.
"""
import argparse
import ast
import hashlib
import json
import re
import sys
from pathlib import Path

REQUIRED = ("SPL", "DTB", "KERNEL", "APP2")
SHA = re.compile(r"[0-9a-f]{64}\Z")
# Third-party report on one device; diagnostic evidence only. Never a build allowlist.
# https://github.com/openlsc/firmware/issues/15#issuecomment-8041398381
REPORTED_61042 = {
    "SPL": "1bda753961abb49ba9bed9847e673dea3916f83a9ef8dd7af6f7d9ca8bc937ab",
    "DTB": "f8f239dca8de3f9d0b84faab774ea3c23c6fb98d3a195f8bd4288ca632ed80fe",
    "KERNEL": "74e2299281b6cf0f9de1f9e5b69d5fab0419e660d7dcde42ad52a4dcd4552dd8",
    "APP2": "24fe1e4266da8095dd3dfa5e963dbffede20d063788e6d8a565e04acfdf40779"
}
EXPECTED_BASE = Path(__file__).resolve().parents[2] / "firmware" / "board" / "av100" / "compose.py"

def baseline(compose_text):
    tree = ast.parse(compose_text)
    vals = {}
    for node in tree.body:
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name) and target.id in {"STOCK", "PARTS"}:
                    if target.id in vals:
                        raise ValueError("duplicate baseline assignment")
                    vals[target.id] = ast.literal_eval(node.value)
    stock = vals.get("STOCK")
    parts = vals.get("PARTS")
    if not isinstance(stock, dict) or set(stock) != set(REQUIRED) or not isinstance(parts, list):
        raise ValueError("invalid frozen baseline")
    sizes = {}
    for name, offset, size in parts:
        if not isinstance(name, str) or type(size) is not int or type(offset) is not int or offset < 0 or size <= 0 or name in sizes:
            raise ValueError("invalid partition table")
        sizes[name] = size
    if not all(name in sizes and isinstance(stock[name], str) and SHA.fullmatch(stock[name]) for name in REQUIRED):
        raise ValueError("invalid baseline fingerprint")
    return {name: {"size": sizes[name], "sha256": stock[name]} for name in REQUIRED}

def evidence_pairs(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise ValueError("duplicate evidence field")
        out[key] = value
    return out

def compare(expected, evidence):
    if not isinstance(evidence, dict) or set(evidence) != set(REQUIRED):
        raise ValueError("exactly four partition entries required")
    result = {}
    for name in REQUIRED:
        item = evidence[name]
        if not isinstance(item, dict) or set(item) != {"size", "sha256"}:
            raise ValueError("invalid evidence fields")
        if type(item["size"]) is not int or item["size"] < 0 or not isinstance(item["sha256"], str) or not SHA.fullmatch(item["sha256"]):
            raise ValueError("invalid evidence format")
        result[name] = ("MATCH" if item == expected[name] else
                        "SIZE_MISMATCH" if item["size"] != expected[name]["size"] else
                        "FINGERPRINT_MISMATCH")
    return result

def classify(frozen, evidence):
    # The complete tuple must match one profile. No cross-version mix.
    result = compare(frozen, evidence)
    if all(v == "MATCH" for v in result.values()):
        return "FROZEN_BASELINE", result
    reported = {n: {"size": frozen[n]["size"], "sha256": REPORTED_61042[n]} for n in REQUIRED}
    candidate_result = compare(reported, evidence)
    if all(v == "MATCH" for v in candidate_result.values()):
        return "REPORTED_6.10.42", candidate_result
    return "UNVERIFIED", result

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path, help="Local JSON with only size and sha256 for SPL, DTB, KERNEL, APP2")
    args = parser.parse_args(argv)
    try:
        # Keep inputs narrowly bounded; no raw firmware dumps, no file creation.
        with EXPECTED_BASE.open("r", encoding="utf-8") as f:
            src = f.read(128 * 1024 + 1)
        if len(src) > 128 * 1024:
            raise ValueError("baseline exceeds bound")
        with args.evidence.open("r", encoding="utf-8") as f:
            text = f.read(4097)
        if len(text) > 4096:
            raise ValueError("evidence exceeds bound")
        profile, result = classify(baseline(src), json.loads(text, object_pairs_hook=evidence_pairs))
    except (OSError, ValueError, SyntaxError, TypeError):
        print("EVIDENCE_INVALID_OR_MISSING — hardware compatibility not established.")
        return 2
    for name, status in result.items():
        print(f"{name}: {status}")
    if profile == "FROZEN_BASELINE":
        print("FROZEN_BASELINE_MATCH — not approval to boot, install, or flash.")
        return 0
    if profile == "REPORTED_6.10.42":
        print("REPORTED_6.10.42_MATCH — third-party evidence only; composer remains blocked. No boot or flash approved.")
        return 3
    print("UNVERIFIED — do not bypass the guard; compatibility engineering required.")
    return 1

if __name__ == "__main__":
    sys.exit(main())
