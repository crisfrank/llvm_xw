#!/usr/bin/env bash

###############################################################################
#
#  LLVM Build Script
#
#  Description:
#      Configure, build and install LLVM.
#
#  Usage:
#
#      source scripts/env.sh
#      ./scripts/build.sh
#
###############################################################################

set -euo pipefail

########################################
# Check Environment
########################################

check_environment()
{
    if [[ -z "${LLVM_ROOT:-}" ]]; then
        echo "ERROR: LLVM environment is not initialized."
        echo
        echo "Please run:"
        echo "    source scripts/env.sh"
        echo
        exit 1
    fi
}

########################################
# Directories
########################################

init_directories()
{
    BUILD_DIR="${LLVM_ROOT}/build/${LLVM_BUILD_TYPE,,}"
    INSTALL_DIR="${LLVM_ROOT}/install/${LLVM_BUILD_TYPE,,}"
    SOURCE_DIR="${LLVM_ROOT}/llvm"

    export BUILD_DIR
    export INSTALL_DIR
    export SOURCE_DIR
}

########################################
# Check Tools
########################################

check_tools()
{
    command -v cmake >/dev/null 2>&1 || {
        echo "ERROR: cmake not found."
        exit 1
    }

    command -v ninja >/dev/null 2>&1 || {
        echo "ERROR: ninja not found."
        exit 1
    }
}

########################################
# Configure
########################################

configure()
{
    echo
    echo "==> Configure LLVM"

    mkdir -p "${BUILD_DIR}"
    mkdir -p "${INSTALL_DIR}"

    cmake \
        -S "${SOURCE_DIR}" \
        -B "${BUILD_DIR}" \
        -G "${LLVM_GENERATOR}" \
        -DCMAKE_C_COMPILER="${CC:-/usr/bin/gcc}" \
        -DCMAKE_CXX_COMPILER="${CXX:-/usr/bin/g++}" \
        -DCMAKE_BUILD_TYPE="${LLVM_BUILD_TYPE}" \
        -DCMAKE_INSTALL_PREFIX="${INSTALL_DIR}" \
        -DLLVM_ENABLE_PROJECTS="${LLVM_ENABLE_PROJECTS}" \
        -DLLVM_TARGETS_TO_BUILD="${LLVM_TARGETS_TO_BUILD}" \
        -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD="${LLVM_EXPERIMENTAL_TARGETS_TO_BUILD}" \
        -DLLVM_ENABLE_ASSERTIONS="${LLVM_ENABLE_ASSERTIONS}" \
        -DLLVM_ENABLE_RTTI="${LLVM_ENABLE_RTTI}"
}

########################################
# Build
########################################

build()
{
    echo
    echo "==> Build LLVM"

    cmake --build "${BUILD_DIR}" --parallel "$(nproc)"
}

########################################
# Install
########################################

install_compiler()
{
    echo
    echo "==> Install LLVM"

    cmake --install "${BUILD_DIR}" --prefix "${INSTALL_DIR}"
}

########################################
# Summary
########################################

print_summary()
{    
    BUILD_TIME=$(date "+%Y-%m-%d %H:%M:%S")

    echo
    echo "=============================================================="
    echo "                LLVM Build Finished Successfully"
    echo "=============================================================="
    echo
    echo "Environment   : ${LLVM_ENV}"
    echo "Build Type    : ${LLVM_BUILD_TYPE}"
    echo
    echo "LLVM Commit   : ${LLVM_COMMIT_SHORT}"
    echo
    echo "Source Dir    : ${SOURCE_DIR}"
    echo "Build Dir     : ${BUILD_DIR}"
    echo "Install Dir   : ${INSTALL_DIR}"
    echo "Core Targets  : ${LLVM_TARGETS_TO_BUILD}"
    echo "Experimental  : ${LLVM_EXPERIMENTAL_TARGETS_TO_BUILD}"
    echo
    echo "Clang         : ${INSTALL_DIR}/bin/clang"
    echo "Clang++       : ${INSTALL_DIR}/bin/clang++"
    echo
    echo "Build Time    : ${BUILD_TIME}"
    echo
    echo "===============================   ==============================="
}

########################################
# Main
########################################

main()
{
    check_environment

    init_directories

    check_tools

    echo
    echo "=============================================================="
    echo "LLVM Build"
    echo "=============================================================="
    echo
    echo "Environment : ${LLVM_ENV}"
    echo "Build Type  : ${LLVM_BUILD_TYPE}"
    echo

    configure

    build

    install_compiler

    print_summary
}

main
