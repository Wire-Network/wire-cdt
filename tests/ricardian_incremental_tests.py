"""Check incremental ABI generation for explicit (WIRE-451) and source-adjacent (WIRE-453) Ricardian files."""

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


def check_source_ricardian_files(root, cdt, repo, include):
    """Build with both files beside hello.cpp, then change one input per rebuild."""
    source = root / "source,with,commas"
    build = root / "source-build"
    shutil.copytree(repo / "tests/ricardian_source", source)
    shutil.copyfile(repo / "examples/hello/src/hello.cpp", source / "hello.cpp")
    shutil.copyfile(repo / "examples/hello/include/hello.hpp", source / "hello.hpp")
    contracts = source / "hello.contracts.md"
    clauses = source / "hello.clauses.md"
    contract_heading = '<h1 class="contract">hi</h1>\n\n'
    clause_heading = '<h1 class="clause">Disclaimer</h1>\n\n'

    def assert_ricardian_abi(contract, clause):
        """Check both texts so an edit cannot silently drop the other file."""
        abi = json.loads(build_abi(build))
        actions = {action["name"]: action["ricardian_contract"] for action in abi["actions"]}
        if actions["hi"] != contract:
            raise AssertionError(f"Expected hi contract {contract!r}, got {actions['hi']!r}")
        expected = [{"id": "Disclaimer", "body": clause}]
        if abi["ricardian_clauses"] != expected:
            raise AssertionError(f"Expected clauses {expected}, got {abi['ricardian_clauses']}")

    contracts.write_text(contract_heading + "Original contract")
    clauses.write_text(clause_heading + "Original clause")
    configure(source, build, cdt, include)
    assert_ricardian_abi("Original contract", "Original clause")
    contracts.write_text(contract_heading + "Updated contract")
    assert_ricardian_abi("Updated contract", "Original clause")
    clauses.write_text(clause_heading + "Updated clause")
    assert_ricardian_abi("Updated contract", "Updated clause")

    # A caller can override one source-adjacent file and keep the other as a fallback.
    explicit = source / "ricardian"
    explicit.mkdir()
    (explicit / contracts.name).write_text(contract_heading + "Explicit contract")
    with (source / "CMakeLists.txt").open("a") as cmake:
        cmake.write('target_ricardian_directory(hello "${CMAKE_CURRENT_SOURCE_DIR}/ricardian")\n')
    assert_ricardian_abi("Explicit contract", "Updated clause")


def main(cdt, repo, include):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        check_source_ricardian_files(root, cdt, repo, include)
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
