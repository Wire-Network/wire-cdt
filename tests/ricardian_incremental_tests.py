"""WIRE-451: compare incremental and clean ABIs for clause additions, removals, and cross-directory edits."""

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


def build_abi(build, abi_path="hello.abi"):
    subprocess.run(["cmake", "--build", build], check=True)
    return (build / abi_path).read_bytes()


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

        parent = root / "parent"
        shutil.copytree(repo / "tests/ricardian_incremental", parent)
        shutil.copyfile(hello / "src/hello.cpp", parent / "contract/hello.cpp")
        shutil.copytree(hello / "include", parent / "contract/include")
        parent_clause = parent / "hello.clauses.md"
        shutil.copyfile(fixture, parent_clause)
        nested = root / "parent-incremental"
        configure(parent, nested, cdt, include)
        abi_path = "contract/hello.abi"
        assert_clauses(build_abi(nested, abi_path), ["Disclaimer"])
        parent_clause.write_text('<h1 class="clause">Disclaimer</h1>\n\nUpdated wording.\n')
        edited = build_abi(nested, abi_path)
        clean = root / "parent-clean"
        configure(parent, clean, cdt, include)
        if edited != build_abi(clean, abi_path):
            raise AssertionError("Cross-directory edit produced a different ABI from a clean build")
        if json.loads(edited)["ricardian_clauses"] != [{"id": "Disclaimer", "body": "Updated wording."}]:
            raise AssertionError("Expected updated clause wording in the ABI")


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
