# Contributing

Thanks for improving the RS‑232 simulation!

## Workflow

1. Create a feature branch.
2. Build both mocks and run the full test suite locally.
3. Open a PR with a clear description and reproduction steps for any bug fix.

## Commit hints

- Use imperative tense and reference areas: `c: socket init retries` or `py: add UARTSim.wait_for_echo`.
- Keep commits focused; small PRs merge faster.

## Tests

- Add/extend tests in `tests/` for new control-line behaviors or data paths.
- Keep tests deterministic; rely on `wait_for_signal(..., timeout=...)` helpers rather than sleeps where possible.

## Code of Conduct

Be kind and constructive. Review others like you’d want to be reviewed.
