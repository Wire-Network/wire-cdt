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

        build_target("handwritten_abi")
        build_target("handwritten")
        supplied = repo / "tests/unit/test_contracts/capi/capi_tests.abi"
        if (build / "handwritten/handwritten.abi").read_bytes() != supplied.read_bytes():
            raise AssertionError("Contract build changed the supplied ABI")

        contracts = {
            "hello": {"hi", "check", "checkwithrv"},
            "multidir_contract": {"seta", "setb"},
            "raw_apply": set(),
        }
        build_target("consume_abi")
        if (build / "hello-copy.abi").read_bytes() != (build / "hello.abi").read_bytes():
            raise AssertionError("File dependency consumed the wrong ABI")
        for target, actions in contracts.items():
            abi = build / f"{target}.abi"
            wasm = build / f"{target}.wasm"
            build_target(target)
            objects = list((build / "CMakeFiles" / f"{target}.dir").rglob("*.obj"))
            if not objects:
                raise AssertionError(f"No contract objects found for {target}")
            object_times = [obj.stat().st_mtime_ns for obj in objects]
            if actions:
                clean = abi.read_bytes()
                if {entry["name"] for entry in json.loads(clean)["actions"]} != actions:
                    raise AssertionError(f"Unexpected actions in {abi}")
                abi.unlink()
                build_target(target)
                if abi.read_bytes() != clean:
                    raise AssertionError(f"{abi} differs from clean build")
            elif abi.exists():
                raise AssertionError(f"Unexpected ABI for {target}")

            linked = wasm.stat().st_mtime_ns
            build_target(target)
            if wasm.stat().st_mtime_ns != linked:
                raise AssertionError(f"Unchanged {target} relinked")
            if [obj.stat().st_mtime_ns for obj in objects] != object_times:
                raise AssertionError(f"{target} recompiled")


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:4]), sys.argv[4])
