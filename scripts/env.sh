#!/usr/bin/env bash

###############################################################################
#
#  LLVM Environment Script
#
#  Usage:
#
#      source scripts/env.sh
#
#      source scripts/env.sh release
#      source scripts/env.sh debug
#
#      source scripts/env.sh sim release
#      source scripts/env.sh sim debug
#
#      source scripts/env.sh asic release
#      source scripts/env.sh asic debug
#
###############################################################################

########################################
# Project Root
########################################

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LLVM_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

########################################
# Default Configuration
########################################

LLVM_ENV="SIM"
LLVM_BUILD_TYPE="Release"

########################################
# Parse Arguments
########################################

for arg in "$@"
do
    case "${arg,,}" in

        sim)
            LLVM_ENV="SIM"
            ;;

        asic)
            LLVM_ENV="ASIC"
            ;;

        release)
            LLVM_BUILD_TYPE="Release"
            ;;

        debug)
            LLVM_BUILD_TYPE="Debug"
            ;;

        *)
            echo "Unknown option: ${arg}"
            echo
            echo "Usage:"
            echo "    source scripts/env.sh"
            echo "    source scripts/env.sh release"
            echo "    source scripts/env.sh debug"
            echo "    source scripts/env.sh sim debug"
            echo "    source scripts/env.sh asic release"
            return 1
            ;;
    esac
done

########################################
# LLVM Configuration
########################################

export LLVM_ROOT

export LLVM_ENV
export LLVM_BUILD_TYPE

export LLVM_SOURCE_DIR="${LLVM_ROOT}/llvm"

export LLVM_GENERATOR="Ninja"

export LLVM_ENABLE_PROJECTS="clang;lld"

export LLVM_TARGETS_TO_BUILD="${LLVM_TARGETS_TO_BUILD:-X86}"
export LLVM_EXPERIMENTAL_TARGETS_TO_BUILD="${LLVM_EXPERIMENTAL_TARGETS_TO_BUILD:-XIA}"

export CC="${CC:-clang}"
export CXX="${CXX:-clang++}"
#
# Future options
#
# ON / OFF
#

export LLVM_ENABLE_ASSERTIONS="ON"

export LLVM_ENABLE_RTTI="ON"

########################################
# Build and Install Directories
########################################

LLVM_BUILD_DIR="${LLVM_ROOT}/build/${LLVM_BUILD_TYPE,,}"
LLVM_INSTALL_DIR="${LLVM_ROOT}/install/${LLVM_BUILD_TYPE,,}"

LLVM_BUILD_BIN="${LLVM_BUILD_DIR}/bin"
LLVM_BIN="${LLVM_INSTALL_DIR}/bin"

export LLVM_BUILD_DIR
export LLVM_INSTALL_DIR
export LLVM_BUILD_BIN
export LLVM_BIN

########################################
# Compiler Version
########################################

LLVM_COMMIT_ID="$(git -C "${LLVM_ROOT}" rev-parse HEAD 2>/dev/null || echo "UNKNOWN")"

export LLVM_COMMIT_ID

export LLVM_COMMIT_SHORT="${LLVM_COMMIT_ID:0:8}"

########################################
# Remove Previous LLVM PATH
########################################

clean_path()
{
    local NEW_PATH=""
    local ENTRY

    IFS=':' read -ra PATH_LIST <<< "${PATH}"

    for ENTRY in "${PATH_LIST[@]}"
    do
        #
        # Remove previous LLVM build/install tool directories
        #
        if [[ "${ENTRY}" == "${LLVM_ROOT}/install/"* ||
              "${ENTRY}" == "${LLVM_ROOT}/build/"*/bin ]]; then
            continue
        fi

        if [[ -z "${NEW_PATH}" ]]; then
            NEW_PATH="${ENTRY}"
        else
            NEW_PATH="${NEW_PATH}:${ENTRY}"
        fi
    done

    export PATH="${NEW_PATH}"
}

########################################
# Add LLVM PATH
########################################

setup_path()
{
    clean_path

    # Prefer installed compiler tools while retaining build-only test tools
    # such as llvm-lit and FileCheck.
    export PATH="${LLVM_BIN}:${LLVM_BUILD_BIN}:${PATH}"
}

########################################
# Display
########################################

print_summary()
{
    echo

    echo "=============================================================="
    echo "LLVM Environment Loaded"
    echo "=============================================================="

    echo
    echo "Environment   : ${LLVM_ENV}"
    echo "Build Type    : ${LLVM_BUILD_TYPE}"

    echo
    echo "Project Root  : ${LLVM_ROOT}"
    echo "Source Dir    : ${LLVM_SOURCE_DIR}"
    echo "Build Dir     : ${LLVM_BUILD_DIR}"
    echo "Install Dir   : ${LLVM_INSTALL_DIR}"

    echo "Core Targets  : ${LLVM_TARGETS_TO_BUILD}"
    echo "Experimental  : ${LLVM_EXPERIMENTAL_TARGETS_TO_BUILD}"

    echo
    echo "Compiler      : ${LLVM_BIN}/clang"

    echo
    echo "Commit ID     : ${LLVM_COMMIT_SHORT}"

    echo
    echo "PATH Updated"

    echo
    echo "=============================================================="
    echo
}

########################################
# Main
########################################

main()
{
    setup_path

    print_summary
}

main
