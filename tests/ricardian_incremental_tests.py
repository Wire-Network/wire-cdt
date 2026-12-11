"""WIRE-451: compare the incremental hello ABI with clean builds after adding and removing a clause."""

import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def configure(source, build, cdt, include):
    subprocess.run([
        "cmake", "-S", source, "-B", build, "-G", "Ninja",
        f"-DCMAKE_TOOLCHAIN_FILE={cdt}/CDTWasmToolchain.cmake",
        f"-Dcdt_DIR={cdt}", f"-DCDT_CONTRACT_INCLUDE_PATH={include}",
    ], check=True)


def build_abi(build):
    subprocess.run(["cmake", "--build", build], check=True)
    return (build / "hello.abi").read_bytes()


def assert_clauses(abi, expected):
    ids = [clause["id"] for clause in json.loads(abi)["ricardian_clauses"]]
    if ids != expected:
        raise AssertionError(f"Expected Ricardian clauses {expected}, got {ids}")


def main(cdt, repo, include):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        hello = root / "hello"
        shutil.copytree(repo / "examples/hello", hello)
        clauses = hello / "ricardian/hello.clauses.md"
        incremental = root / "incremental"
        configure(hello / "src", incremental, cdt, include)
        assert_clauses(build_abi(incremental), [])

        def compare_with_clean(clean, expected):
            abi = build_abi(incremental)
            assert_clauses(abi, expected)
            configure(hello / "src", clean, cdt, include)
            if abi != build_abi(clean):
                raise AssertionError(f"Incremental ABI differs from {clean.name} ABI")

        fixture = repo / "tests/toolchain/abigen-pass/ricardian_contract_test.clauses.md"
        shutil.copyfile(fixture, clauses)
        compare_with_clean(root / "clean-with-clause", ["Disclaimer"])
        clauses.unlink()
        compare_with_clean(root / "clean-without-clause", [])


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
