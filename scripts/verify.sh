#!/usr/bin/env bash
# Local Linux/macOS verification: build, tests and repository checks.
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${BUILD_DIR:-${repo_root}/build}"
generator="${CMAKE_GENERATOR:-Ninja}"

cmake -S "${repo_root}" -B "${build_dir}" -G "${generator}" -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}"
cmake --build "${build_dir}"
ctest --test-dir "${build_dir}" --output-on-failure
python3 "${repo_root}/tools/check_repo.py"
python3 "${repo_root}/tools/validate_skills.py"
echo "Verification finished successfully."
