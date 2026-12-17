"""Test Ricardian ABI inputs: rebuilds after edits across directories, source-adjacent files and search order."""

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


CONTRACT_HEADING = '<h1 class="contract">hi</h1>\n\n'
CLAUSE_HEADING = '<h1 class="clause">Disclaimer</h1>\n\n'


def copy_source_contract(repo, source):
    """Copy the hello contract into `source` with the add_contract project that builds it there."""
    shutil.copytree(repo / "tests/ricardian_source", source)
    shutil.copyfile(repo / "examples/hello/src/hello.cpp", source / "hello.cpp")
    shutil.copyfile(repo / "examples/hello/include/hello.hpp", source / "hello.hpp")


def add_explicit_directory(source, contract):
    """Register `source`/ricardian with target_ricardian_directory, holding only a contracts file."""
    explicit = source / "ricardian"
    explicit.mkdir()
    (explicit / "hello.contracts.md").write_text(CONTRACT_HEADING + contract)
    with (source / "CMakeLists.txt").open("a") as cmake:
        cmake.write('target_ricardian_directory(hello "${CMAKE_CURRENT_SOURCE_DIR}/ricardian")\n')


def assert_ricardian_abi(build, contract, clause):
    """Rebuild and check both texts, so an edit cannot silently drop the other file."""
    abi = json.loads(build_abi(build))
    actions = {action["name"]: action["ricardian_contract"] for action in abi["actions"]}
    if actions["hi"] != contract:
        raise AssertionError(f"Expected hi contract {contract!r}, got {actions['hi']!r}")
    expected = [{"id": "Disclaimer", "body": clause}]
    if abi["ricardian_clauses"] != expected:
        raise AssertionError(f"Expected clauses {expected}, got {abi['ricardian_clauses']}")


def check_source_ricardian_files(root, cdt, repo, include):
    """Build with both files beside hello.cpp, then change one input per rebuild."""
    source = root / "source,with,commas"
    build = root / "source-build"
    copy_source_contract(repo, source)
    contracts = source / "hello.contracts.md"
    clauses = source / "hello.clauses.md"

    contracts.write_text(CONTRACT_HEADING + "Original contract")
    clauses.write_text(CLAUSE_HEADING + "Original clause")
    configure(source, build, cdt, include)
    assert_ricardian_abi(build, "Original contract", "Original clause")
    contracts.write_text(CONTRACT_HEADING + "Updated contract")
    assert_ricardian_abi(build, "Updated contract", "Original clause")
    clauses.write_text(CLAUSE_HEADING + "Updated clause")
    assert_ricardian_abi(build, "Updated contract", "Updated clause")

    # A caller can override one source-adjacent file and keep the other as a fallback.
    add_explicit_directory(source, "Explicit contract")
    assert_ricardian_abi(build, "Explicit contract", "Updated clause")


def check_nested_source_ricardian_files(root, cdt, repo, include):
    """Find and track the files beside a source in a subdirectory of the CMakeLists.txt that adds it."""
    project = root / "nested"
    source = project / "src"
    build = root / "nested-build"
    source.mkdir(parents=True)
    shutil.copyfile(repo / "examples/hello/src/hello.cpp", source / "hello.cpp")
    shutil.copyfile(repo / "examples/hello/include/hello.hpp", source / "hello.hpp")
    (project / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(hello)\n"
        "find_package(cdt REQUIRED)\n"
        "add_contract(hello hello src/hello.cpp)\n"
        'target_include_directories(hello PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")\n'
    )
    contracts = source / "hello.contracts.md"
    clauses = source / "hello.clauses.md"
    contracts.write_text(CONTRACT_HEADING + "Nested contract")
    clauses.write_text(CLAUSE_HEADING + "Nested clause")
    configure(project, build, cdt, include)
    assert_ricardian_abi(build, "Nested contract", "Nested clause")
    contracts.write_text(CONTRACT_HEADING + "Updated nested contract")
    assert_ricardian_abi(build, "Updated nested contract", "Nested clause")
    clauses.write_text(CLAUSE_HEADING + "Updated nested clause")
    assert_ricardian_abi(build, "Updated nested contract", "Updated nested clause")


def check_explicit_directory_precedes_working_directory(root, cdt, repo, include):
    """In an in-source build the compiler runs beside the contract, yet an explicit directory still wins."""
    source = root / "in-source"
    copy_source_contract(repo, source)
    (source / "hello.contracts.md").write_text(CONTRACT_HEADING + "Working directory contract")
    add_explicit_directory(source, "Explicit contract")
    configure(source, source, cdt, include)
    actions = {action["name"]: action["ricardian_contract"] for action in json.loads(build_abi(source))["actions"]}
    if actions["hi"] != "Explicit contract":
        raise AssertionError(f"Expected the explicit directory's hi contract, got {actions['hi']!r}")


def main(cdt, repo, include):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        check_source_ricardian_files(root, cdt, repo, include)
        check_nested_source_ricardian_files(root, cdt, repo, include)
        check_explicit_directory_precedes_working_directory(root, cdt, repo, include)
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
