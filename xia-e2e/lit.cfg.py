# -*- Python -*-

import os
import shlex
import sys
from pathlib import Path

import lit.formats


config.name = "XIA end-to-end"
config.test_format = lit.formats.ShTest(execute_external=True)
config.suffixes = [".cu", ".ll", ".mir"]
config.excludes = ["README.md", "lit.cfg.py"]

test_source_root = Path(__file__).resolve().parent
llvm_root = test_source_root.parent

config.test_source_root = str(test_source_root)
config.test_exec_root = os.environ.get(
    "XIA_E2E_TEST_EXEC_ROOT", str(llvm_root / "build" / "xia-e2e")
)


def configured_path(environment_variable, default):
    value = os.environ.get(environment_variable)
    # Keep compiler-driver symlinks intact: resolving clang++ to clang changes
    # argv[0] and makes Clang omit the C++ standard library during the link.
    selected = Path(value).expanduser() if value else default
    return Path(os.path.abspath(selected))


llvm_tools_dir = configured_path(
    "XIA_LLVM_TOOLS_DIR", llvm_root / "build" / "release" / "bin"
)
xrt_root = configured_path("XIA_XRT_ROOT", llvm_root.parent / "xrt")
clangxx = configured_path(
    "XIA_CLANGXX", llvm_root / "install" / "release" / "bin" / "clang++"
)
runtime_library = configured_path(
    "XIA_SIM_RUNTIME_LIBRARY", xrt_root / "build" / "libxia_sim_runtime.a"
)

xiasimcc = xrt_root / "tools" / "xiasimcc.py"
filecheck = llvm_tools_dir / "FileCheck"
llc = llvm_tools_dir / "llc"

required_paths = {
    "Clang C++ compiler": clangxx,
    "FileCheck": filecheck,
    "llc": llc,
    "xrt compiler driver": xiasimcc,
    "xrt runtime library": runtime_library,
    "xrt CUDA compatibility header": xrt_root / "include" / "cuda_runtime.h",
}
missing = [f"  {description}: {path}" for description, path in required_paths.items()
           if not path.is_file()]
if missing:
    lit_config.fatal(
        "XIA end-to-end prerequisites are missing:\n"
        + "\n".join(missing)
        + "\nExpected the runtime in the xrt project beside llvm-xw. "
        "Set XIA_XRT_ROOT/XIA_LLVM_TOOLS_DIR/XIA_CLANGXX or build the "
        "missing component. For runtime failures, inspect the sibling xrt "
        "project first."
    )


def quote(path):
    return shlex.quote(str(path))


xiasimcc_command = " ".join(
    [
        quote(sys.executable),
        quote(xiasimcc),
        "--compiler",
        quote(clangxx),
        "--runtime-root",
        quote(xrt_root),
        "--runtime-library",
        quote(runtime_library),
        "--verbose",
    ]
)

config.substitutions.extend(
    [
        ("%xiasimcc", xiasimcc_command),
        ("%FileCheck", quote(filecheck)),
        ("%llc", quote(llc)),
        ("%xrt-root", quote(xrt_root)),
    ]
)

old_path = config.environment.get("PATH", os.environ.get("PATH", ""))
config.environment["PATH"] = os.pathsep.join([str(llvm_tools_dir), old_path])

