#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Rewrites va_c_libs 2.x identifiers to the 3.0 names, in place. Review the diff afterwards.
# Usage: tools/migrate-3.0.sh FILE...
exec perl "$(dirname "$0")/migrate-3.0.pl" "$@"
