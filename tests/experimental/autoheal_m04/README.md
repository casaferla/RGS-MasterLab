# AutoHeal M04 deterministic local dry fixtures (NON-FQ)

Standalone experimental target. Compiled into the opt-in AUTOHEAL external
experiment graph only. No productive DSP/detector source is modified or
activated by this target.

The executable accepts:
  --mode standard|extended
  --output-dir DIRECTORY
  --seed INTEGER

It writes local_dry_results.csv, local_dry_summary.json and
local_dry_report.txt into the output directory. Exit code:
  0 = all mandatory module fixtures PASS or verified BYPASS
  1 = algorithmic/invariant failure
  2 = infrastructure or mandatory coverage unavailable

Standard runs one deterministic fixture per module and one verified explicit
bypass fixture. Extended adds rate/configuration variants and a deterministic
repeat pass; repeated fixtures must produce identical status and PCM digest.
