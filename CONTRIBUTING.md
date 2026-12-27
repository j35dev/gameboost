# Contributing to GameBoost

Thanks for your interest in improving GameBoost. Bug reports, ideas and focused pull requests are all welcome.

## Reporting bugs and suggesting changes

- Open a GitHub issue with a short title and the steps to reproduce.
- Include your Windows version, what you expected, and what happened instead. If it is a UI issue, add a screenshot.
- Redact process names or paths you do not want to share publicly.
- For a feature request, describe the problem you want solved before proposing an implementation.

## Development setup

Requirements:

- Windows 10 or 11 (x64).
- [Blood](https://github.com/anomalyco/blood) 0.0.23 or a compatible release. Follow its installation instructions and make sure `blood` is on your `PATH`.
- Python 3 with Pillow for regenerating the Windows executable icon: `python -m pip install pillow`.

Clone the repository and fetch the pinned Blood packages:

```powershell
git clone https://github.com/j35dev/gameboost.git
cd gameboost
blood pkg fetch
```

## Checks and builds

Run these before opening a pull request:

```powershell
blood check
blood test
blood build --release -o GameBoost.exe
python embed_icon.py
```

Then launch `.\GameBoost.exe` and check the changed flow manually on Windows.

`GameBoost.exe` and other build outputs are git-ignored. Do not commit them.

## Coding guidelines

- Follow the existing Blood style in `main.blood`: small focused helpers, explicit types, and tests alongside the logic they cover.
- Run `blood check` and `blood test` after every edit. Add or update tests for parsing, keep rules, memory math, or close-command behavior you change.
- Keep safety behavior intact:
  - Nothing is closed until the user presses **FREE EVERYTHING**.
  - Apps with an open window are asked to close gracefully and are never force-killed while that window is open.
  - The keep list in `SCAN` and the user confirmation flow must not be bypassed.
  - Do not add network calls or telemetry. GameBoost must stay local and offline.
- Windows-only native code belongs in the C helper next to `win_icon.c`; keep it minimal and compiled through `package.blood`.
- To change the crest, update `gameboost-icon.png`, regenerate the `ICON_W` / `ICON_H` / `ICON_B64` constants in `icon.blood`, and run `python embed_icon.py` to refresh `gameboost.ico` and the executable icon.
- Prefer clear, concise documentation updates alongside behavior changes.

## Pull requests

1. Fork the repository and create a branch from `main`, for example `fix/scan-keep-list` or `docs/usage`.
2. Make focused commits with clear messages describing the change.
3. Ensure `blood check`, `blood test`, the release build, and a manual run pass.
4. Open a pull request explaining the problem, the approach, and how you tested it. Include screenshots for UI changes.
5. Keep the pull request up to date with `main` and resolve review comments.

`main` is protected: changes should go through a pull request, history is kept linear (squash or rebase), and force pushes and branch deletion are blocked. Maintainers may bypass these rules in an emergency.

## License

By contributing, you agree that your contributions are licensed under the repository's [MIT License](LICENSE).
