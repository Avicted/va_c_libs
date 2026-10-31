// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef REPORT_H
#define REPORT_H

/* Diagnostics with the [ERROR]/[WARN]/[OK] tags and their colours. Everything
 * user-visible goes through here so no other module hardcodes an escape code,
 * and so a test can force the colours off without touching the environment. */

#ifdef __GNUC__
#define REPORT_PRINTF(fmt_idx) __attribute__((format(printf, (fmt_idx), (fmt_idx) + 1)))
#else
#define REPORT_PRINTF(fmt_idx)
#endif

/* Resolves colour support per stream: verdicts go to stdout, diagnostics to
 * stderr, and either may be redirected independently. */
void
report_init(void);

/* Forces the colour decision instead of detecting it. For tests, which write to
 * a pipe and would otherwise never see the coloured branch. */
void
report_set_colors(int out, int err);

/* Verdict for a clean commit, on stdout. */
void
report_ok(const char *fmt, ...) REPORT_PRINTF(1);

/* Failure, on stderr. */
void
report_error(const char *fmt, ...) REPORT_PRINTF(1);

/* Non-fatal notice, on stderr. */
void
report_warn(const char *fmt, ...) REPORT_PRINTF(1);

#endif /* REPORT_H */
