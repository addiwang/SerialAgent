#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ASC_BIN="${ASC:-asc}"
cd "${ROOT}/as_counter"
"${ASC_BIN}" assembly/index.ts --target release --outFile "${ROOT}/bin/as_counter_v1.wasm"
rm -f "${ROOT}/bin/as_counter_v1.js" "${ROOT}/bin/as_counter_v1.d.ts"
echo "Built ${ROOT}/bin/as_counter_v1.wasm"
