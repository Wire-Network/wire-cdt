"""Rebuild a missing ABI through its contract target and check the next build is idle."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path


def main(cdt, repo, include, generator):
    with tempfile.TemporaryDirectory() as work:
        build = Path(work)
        subprocess.run([
            "cmake", "-S", repo / "tests/contract_abi_incremental", "-B", build,
            "-G", generator, f"-DCMAKE_TOOLCHAIN_FILE={cdt}/CDTWasmToolchain.cmake",
            f"-Dcdt_DIR={cdt}", f"-DCDT_SOURCE_DIR={repo}",
            f"-DCDT_CONTRACT_INCLUDE_PATH={include}",
        ], check=True)

        def build_target(target):
            subprocess.run(["cmake", "--build", build, "--parallel", "4",
                            "--target", target], check=True)

        contracts = {
            "hello": {"hi", "check", "checkwithrv"},
            "multidir_contract": {"seta", "setb"},
            "raw_apply": set(),
        }
        for target, actions in contracts.items():
            abi = build / f"{target}.abi"
            wasm = build / f"{target}.wasm"
            build_target(target)
            objects = list((build / "CMakeFiles" / f"{target}.dir").rglob("*.obj"))
            assert objects, f"No contract objects found for {target}"
            object_times = [obj.stat().st_mtime_ns for obj in objects]
            if actions:
                clean = abi.read_bytes()
                assert {entry["name"] for entry in json.loads(clean)["actions"]} == actions
                abi.unlink()
                build_target(target)
                assert abi.read_bytes() == clean, f"{abi} differs from clean build"
            else:
                assert not abi.exists(), f"Unexpected ABI for {target}"

            linked = wasm.stat().st_mtime_ns
            build_target(target)
            assert wasm.stat().st_mtime_ns == linked, f"Unchanged {target} relinked"
            assert [obj.stat().st_mtime_ns for obj in objects] == object_times, f"{target} recompiled"


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:4]), sys.argv[4])
